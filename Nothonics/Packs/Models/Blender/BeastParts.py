"""Parts that many animals share: trunks, legs with paws or hooves, eyes with lids, teeth, tongues, ears, coats of fur and their colors."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastTools import *

NOSE = (.055, .045, .045); GUM = (.30, .09, .09); TONGUE = (.62, .24, .24)
def arc(at, r, look, elev, spread=78, tilt=0., n=7, out=1.06):
    """Points on an eyeball from its inner to its outer corner, above (elev > 0) or below."""
    f = unit(look); up = unit(np.array([0, 0, 1.]) - f * f[2]); rt = np.cross(f, up); t = math.radians(tilt); up, rt = up * math.cos(t) - rt * math.sin(t), rt * math.cos(t) + up * math.sin(t); P = []
    for a in np.linspace(-spread, spread, n): e = math.radians(elev * math.cos(math.radians(a * 90 / spread * .98))); a = math.radians(a); P.append(np.array(at) + r * out * (f * math.cos(a) * math.cos(e) + rt * math.sin(a) * math.cos(e) + up * math.sin(e)))
    return P
def eyes(b, bone, at, r, look, tilt=0., open=(38, -34), lid=.24, pupil=.42, slit=1., k=.5, mat='Glaze@eyes', spread=76, mir=True, rim=.3, brow=0., big=1.18):
    """A pair of eyes with lids: a lump, an opening like an almond, and the ball in it. at, look: of the right one. tilt: the outer corner is higher."""
    r = r * big; at = np.array(at, float); f = unit(look); up = unit(np.array([0, 0, 1.]) - f * f[2]); rt = np.cross(f, up); t = math.radians(tilt); up, rt = up * math.cos(t) - rt * math.sin(t), rt * math.cos(t) + up * math.sin(t); M = np.stack([rt, f, up], 1); hi, lo = math.sin(math.radians(open[0])), math.sin(math.radians(-open[1]))
    b.ball(bone, at - f * r * .10, r * 1.24, r * .55, mir=mir); b.ball(bone, at + f * r * .86 + up * r * (hi - lo) * .5, (r * 1.02, r * .92, r * (hi + lo) * .56 + r * .16), r * .12, turn=M, op='cut', mir=mir)
    if brow: b.line(bone, arc(at, r, look, 58, spread * .9, tilt + 6, out=1.22), [r * brow * x for x in (.6, .9, 1.1, 1.15, 1.05, .9, .6)], r * .5, mir=mir)
    b.lids = getattr(b, 'lids', []); b.lids += [(b.w(at * (m, 1, 1)), r * b.S) for m in ((1, -1) if mir else (1,))]; b.eye(bone, at, r, look, pupil, slit, mir, mat, rim=rim)
def paint_lids(b, dark=.28):
    """Dark rims around the eyes."""
    for c, r in getattr(b, 'lids', []): d = np.linalg.norm(b.V - c, axis=1) / r; b.color *= (1 - (1 - dark) * (1 - smooth(d, 1.18, 1.75)))[:, None]
def fangs(b, bone, list_, color=(.93, .88, .76), mat='Bone', mir=True, sides=4, bend=.25, node='body', straight=False):
    """(foot, tip, radius) …: teeth and claws, a little bent."""
    for a, t, r in list_: a, t = np.array(a, float), np.array(t, float); m = (a + t) / 2 + np.array((0, 1, 0)) * bend * np.linalg.norm(t - a) * .5; b.horn(bone, [a, t] if straight else [a, m, t], [r, r * .08] if straight else [r, r * .72, r * .08], mat, sides, 1, color, mir=mir, node=node)
def tooth_row(b, bone, pts, n, long, r, up=False, big=(), mat='Bone', color=(.9, .85, .72), lean=0.):
    """Teeth along a line on one side, and mirrored. big: {number: how many times longer}."""
    P = np.array([tuple(q) for q in curve(pts, 10)]); t = np.linspace(0, len(P) - 1, n); big = dict(big)
    fangs(b, bone, [(p, p + np.array((lean, .12 * long, (1 if up else -1) * long * big.get(i, 1.))), r * (big.get(i, 1.) ** .5)) for i in range(n) for p in [P[int(t[i])]]], color, mat, sides=3, straight=True)
def tongue(b, bone, a, m, e, wide, thick, color=TONGUE):
    o = tube([Vector(x) for x in curve([a, m, e], 4)], [thick * x for x in (.9, 1, 1, 1, 1, .95, .85, .7, .4)], 8, 'Skin'); c = co(o); c[:, 0] *= wide / thick; cc = np.where((np.abs(c[:, 0]) < wide * .18)[:, None], np.array(color) * .75, np.array(color)); put(o, c); me = o.data; b.thing(o, bone, color=color)
def paw(b, leg, r, toes=4, claw=.5, claws=(.12, .10, .09), long=1., flat=.5, spread=1., pad=True, splay=0., ccolor=None, bones=True, cthick=1., csides=4, chook=1.):
    """r: half the width. Toes with knuckles, and claws. leg: Fr, Br. claw: their length in r; cthick: how thick; csides: how round; chook: how much they bend down;
    splay: how far the toes fan out (below 0: closer). Take them from the sheet: see BEASTS.md, Feet."""
    f = b.p(leg + '.foot'); x, y = f[0], f[1]; B = leg + '.foot'; h = r * .95; b.ball(B, (x, y - r * .1, r * .62), (r * .92, r * 1.15 * long, r * .62), r * .5, mir=True)
    for i in range(toes):
        u = (i - (toes - 1) / 2) / max(1, (toes - 1) / 2); a = u * (.30 + splay); mid = 1 - .28 * u * u; root = np.array((x + u * r * .58 * spread, y + r * .35 * long, r * .72)); d = np.array((math.sin(a), math.cos(a), 0)); kn = root + d * r * .62 * mid * long + (0, 0, -r * .08); tip = root + d * r * 1.12 * mid * long; tip[2] = r * .30; w = r * (1.25 / toes) * spread
        b.cone(B, root, w * .9, kn, w * .98, r * .16, mir=True); b.cone(B, kn, w * .98, tip, w * .82, r * .12, mir=True)
        if claw: c0 = tip + d * w * .45 + (0, 0, w * .12); b.horn(B, [c0, c0 + d * claw * r * .5 + (0, 0, claw * r * .10 * chook), c0 + d * claw * r + (0, 0, -min(claw * r * .42 * chook, c0[2] - .001))], [w * .44 * cthick, w * .32 * cthick, w * .03 * (1 + 3 * (cthick - 1))], 'Horn', csides, 1 if csides == 4 else 2, claws)
def leg_front(b, m=1., elbow=.62, wrist=.36, r=(1.9, 1.05, .62, .55), top=.95, scap=(.5, -.02), k=.9, fwd=.0, mus=1.):
    """From the shoulder blade to the wrist, for paws. r: radii in limbs: shoulder, elbow, wrist, pastern. elbow, wrist: between knee and hip, foot and knee."""
    L = b.limb; h, kn, f = b.p('Fr.hip'), b.p('Fr.knee'), b.p('Fr.foot'); e = kn + (h - kn) * elbow * .5 + (0, -.4 * L, 0); w = f + (kn - f) * wrist; w[1] = f[1] - L * .55; K = L * k
    b.cone('body', (h[0] * scap[0], h[1] - L * 1.6, h[2] + b.chest * top), L * 1.0 * m, h + (0, L * .9, -L * .2), L * r[0] * .8 * m, K * 1.3, belly=L * .35 * mus, flat=((1, 0, 0), .72), mir=True)
    b.cone('Fr.hip', h + (0, L * .9, 0), L * r[0] * .85 * m, e + (0, L * .2, L * .8), L * r[1] * 1.35 * m, K * 1.2, belly=L * .22 * mus, mir=True); b.cone('Fr.hip', h + (L * .1, -L * 1.7, L * .5), L * 1.15 * m, e + (0, -L * .35, L * .3), L * r[1] * .85, K, belly=L * .25 * mus, mir=True)
    b.line('body', [h + (L * 1.5 * m, L * .2, L * 1.6), h + (L * 1.6 * m, L * .6, -L * .3)], L * .22, L * .6, op='groove', amp=L * .16 * mus, mir=True)
    b.ball('Fr.hip', e + (0, -L * .55, L * .25), (L * .62, L * .6, L * .8), K * .6, mir=True) # the elbow
    b.cone('Fr.knee', e + (0, L * .15, 0), L * r[1] * 1.12 * m, w, L * r[2] * 1.05, K * .7, belly=L * .14 * mus, mir=True); b.cone('Fr.knee', e + (L * .25, L * .4, -L * .2), L * .55, e + (w - e) * .55 + (L * .1, L * .1, 0), L * .3, K * .5, belly=L * .12 * mus, mir=True)
    b.ball('Fr.knee', w, (L * r[2] * 1.22, L * r[2] * 1.2, L * r[2] * 1.4), K * .35, mir=True); b.ball('Fr.knee', w + (0, -L * r[2] * 1.1, -L * .1), (L * .26, L * .3, L * .32), K * .3, mir=True); b.cone('Fr.foot', w, L * r[2], f + (0, L * .1, L * .35), L * r[3] * 1.2, K * .4, mir=True); return e, w
def leg_back(b, m=1., stifle=(.45, .38), hock=.62, r=(1.3, .62, .56), k=.9, mus=1., thigh=1., hockback=.55, wideat=1.):
    """r: gaskin, hock, pastern, in limbs. stifle: (forward in trunk halves, up from knee to hip); hock: up from foot to knee."""
    L = b.limb; h, kn, f = b.p('Br.hip'), b.p('Br.knee'), b.p('Br.foot'); H = h[2]; K = L * k; s = np.array((kn[0] * wideat, h[1] + b.half * stifle[0] * .6, kn[2] + (h[2] - kn[2]) * stifle[1])); o = f + (0, 0, 0); o[2] = f[2] + (kn[2] - f[2]) * hock; o[1] = min(kn[1], f[1]) - L * hockback; T = b.body * thigh
    b.ball('Br.hip', (h[0] * .92, h[1] - .02 * T, h[2] - T * .18), (T * .52 * m, T * .82, T * 1.0), K * 1.3, mir=True); b.cone('Br.hip', h + (0, T * .25, 0), T * .45 * m, s + (0, -L * .1, L * .3), L * r[0] * 1.05 * m, K * 1.2, belly=L * .3 * mus, mir=True); b.cone('Br.hip', h + (0, -T * .5, T * .1), T * .34 * m, (s + o) / 2 + (0, -L * .2, L * .2), L * .7, K, belly=L * .3 * mus, mir=True)
    b.cone('body', (h[0] * .6, h[1] + T * .1, h[2] + T * .55), T * .34, h + (0, 0, 0), T * .4, K * 1.4, mir=True); b.line('Br.hip', [h + (T * .52 * m, -T * .22, T * .25), h + (T * .55 * m, -T * .3, -T * .4), (s + o) / 2 + (L * .9, -L * .1, L * .6)], L * .22, L * .55, op='groove', amp=L * .18 * mus, mir=True)
    b.ball('Br.hip', s, (L * r[0] * .95, L * r[0], L * r[0] * 1.1), K * .8, mir=True); q = s + (o - s) * .5
    b.cone('Br.hip', s + (0, -L * .2, 0), L * r[0] * 1.05 * m, q, L * (r[0] + r[1]) * .52, K * .7, belly=L * .12 * mus, mir=True); b.cone('Br.knee', q, L * (r[0] + r[1]) * .52, o + (0, L * .15, 0), L * r[1], K * .5, mir=True); b.cone('Br.knee', (s + o) / 2 + (0, -L * .6, L * .2), L * .3, o + (0, -L * .5, L * .3), L * .22, K * .5, mir=True) # and the tendon to the heel
    b.ball('Br.knee', o, (L * r[1] * 1.05, L * r[1] * 1.15, L * r[1] * 1.3), K * .35, mir=True); b.ball('Br.knee', o + (0, -L * .5, L * .28), (L * .33, L * .34, L * .42), K * .35, mir=True); b.cone('Br.knee', o, L * r[1] * .98, f + (0, -L * .35, L * .55), L * r[2], K * .4, mir=True); b.cone('Br.foot', f + (0, -L * .35, L * .6), L * r[2], f + (0, L * .1, L * .2), L * r[2] * 1.25, K * .4, mir=True); return s, o
def leg_hoof(b, front, m=1., T=1., r=(1.9, 1.15, .95, .72, .62), k=.9, mus=1., elbow=.72, fet=.15, stifle=(.33, .55), hockback=.2, cloven=True, tone=.12, size=1.2, tall=1.7, lean=.3):
    """Legs of cattle, deer and pigs. fet: height of the fetlock, as a part of the leg."""
    L = b.limb; e = 'F' if front else 'B'; h, kn, f = b.p(e + 'r.hip'), b.p(e + 'r.knee'), b.p(e + 'r.foot'); K = L * k; fl = np.array((f[0], f[1] - L * .7, f[2] + (kn[2] - f[2]) * fet + L * .5)); R = [L * x * T for x in r]
    if front:
        el = kn + (h - kn) * elbow * .75 + (0, -L * .5, 0); b.cone('body', (h[0] * .55, h[1] - L * 2, h[2] + b.chest * .95), L * 1.1 * m, h + (0, L * 1.3, -L * .3), R[0] * .85 * m, K * 1.4, belly=L * .4 * mus, flat=((1, 0, 0), .72), mir=True); b.cone('Fr.hip', h + (0, L * 1.3, 0), R[0] * .85 * m, el, R[1] * 1.3 * m, K * 1.2, belly=L * .25 * mus, mir=True); b.cone('Fr.hip', h + (0, -L * 1.9, L), L * 1.2 * m, el + (0, -L * .5, 0), R[1] * .85, K, belly=L * .25 * mus, mir=True); b.line('body', [h + (L * 1.6 * m, L * .3, L * 1.8), h + (L * 1.7 * m, L * .9, -L * .2)], L * .22, L * .6, op='groove', amp=L * .16 * mus, mir=True)
        b.cone('Fr.hip', el, R[1] * 1.15 * m, kn + (0, L * .1, L * .9), R[2] * .95, K * .8, belly=L * .16 * mus, mir=True); b.ball('Fr.knee', kn + (0, L * .15, 0), (R[2] * 1.02, R[2] * 1.05, R[2] * 1.35), K * .5, mir=True)
    else:
        s = np.array((kn[0], h[1] + b.half * stifle[0], kn[2] + (h[2] - kn[2]) * stifle[1])); T_ = b.body
        b.ball('Br.hip', (h[0] * .92, h[1], h[2] - T_ * .15), (T_ * .5 * m, T_ * .8, T_ * .95), K * 1.4, mir=True); b.cone('Br.hip', h + (0, T_ * .25, 0), T_ * .42 * m, s, L * 1.5 * m, K * 1.3, belly=L * .3 * mus, mir=True); b.cone('Br.hip', h + (0, -T_ * .5, T_ * .15), T_ * .32 * m, (s + kn) / 2 + (0, -L * .4, L * .5), L * .9, K, belly=L * .3 * mus, mir=True); b.line('Br.hip', [h + (T_ * .5 * m, -T_ * .25, T_ * .3), h + (T_ * .54 * m, -T_ * .3, -T_ * .45)], L * .24, L * .6, op='groove', amp=L * .2 * mus, mir=True)
        b.cone('Br.hip', s, R[1] * 1.4 * m, kn + (0, L * .5, L * 1.1), R[2], K * .8, belly=L * .16 * mus, mir=True); b.ball('Br.knee', kn, (R[2] * .95, R[2] * 1.1, R[2] * 1.4), K * .5, mir=True); b.ball('Br.knee', kn + (0, -L * .95, L * .9), (L * .4, L * .42, L * .6), K * .5, mir=True); b.cone('Br.hip', (s + kn) / 2 + (0, -L * 1.3, L), L * .35, kn + (0, -L * .95, L * 1.1), L * .25, K * .5, mir=True)
    b.cone(e + 'r.knee', kn + (0, 0, -L * .6), R[3], fl, R[4], K * .5, mir=True); b.cone(e + 'r.knee', kn + (0, -L * .6, -L * .8), L * .28, fl + (0, -L * .62, L * .2), L * .27, K * .4, mir=True); b.ball(e + 'r.knee', fl, (R[4] * 1.15, R[4] * 1.25, R[4] * 1.2), K * .4, mir=True); b.cone(e + 'r.foot', fl, R[4], f + (0, L * .15, L * tall * .55), R[4] * 1.1, K * .4, mir=True)
    if cloven:
        for sd in (-1, 1): b.cone(e + 'r.foot', fl + (sd * L * .2, L * .2, -L * .3), R[4] * .55, f + (sd * L * .38 * size, L * .3, L * tall * .4), L * .46, K * .15, mir=True)
        for x in ('Fr', 'Fl') if front else ('Br', 'Bl'):
            g = b.p(x + '.foot')
            for sd in (-1, 1): split_hoof(b, x + '.foot', (g[0] + sd * L * .42 * size, g[1] + L * .35), L * .62 * size, L * tall, tone, sd)
            for sd in (-1, 1): b.horn(x + '.foot', [(g[0] + sd * L * .42, fl[1] - L * .38, fl[2] - L * .15), (g[0] + sd * L * .5, fl[1] - L * .72, fl[2] - L * .55)], [L * .24, L * .1], 'Horn', 5, 1, (tone, tone * .86, tone * .72), mir=False)
    else:
        import BeastHorse
        for x in ('Fr', 'Fl') if front else ('Br', 'Bl'): g = b.p(x + '.foot'); BeastHorse.hoof(b, x + '.foot', (g[0], g[1] + L * .4), L * 1.05 * size, L * tall, tone, lean)
def split_hoof(b, bone, at, r, tall, tone, sd):
    V = []; F = []; n = 10; x, y = at; rows = [(0, 1.), (.15, 1.0), (.6, .82), (1., .62), (1.03, .3)]
    for h, w in rows:
        for j in range(n): a = j / n * math.tau; c, s = math.sin(a), math.cos(a); V.append((x + c * r * w * .72 - sd * r * .1 * (s > .5), y + s * r * w * (1.75 if s > 0 else .95) * (1 - .15 * (s > 0) * h) - h * tall * .3, max(0, h * tall * (1 - .35 * max(0, -s) * 0)) + .001))
    for i in range(len(rows) - 1):
        for j in range(n): a, c = i * n + j, i * n + (j + 1) % n; F += [(a, c + n, c), (a, a + n, c + n)]
    F += [(0, i, i + 1) for i in range(1, n - 1)]; b.bit(V, F, 'Horn', bone, (tone, tone * .86, tone * .72), uv=[(j / n * .2, h * tall) for h, _ in rows for j in range(n)])
def trunk(b, rows, k=.05, **q):
    """rows: (y in halves of the length, top and bottom in body radii from the middle, half width in body radii[, where it is widest])."""
    B = b.body; b.loft('body', [(r[0] * b.half, b.y + r[1] * B, b.y + r[2] * B, r[3] * B) + tuple(r[4:]) for r in rows], k, **q)
def neck(b, i, rows, k=.05, pitch=None):
    """rows: (along the neck 0..1, top, bottom, half width), in chest radii."""
    C = b.chest; b.frame(b.p(f'n{i}.0'), b.aside[i], b.rise + (.25 * (i % 2) if b.heads > 2 else 0)); n = b.necks; L = b.neck; B = [(-.25 * L, 'body')] + [(L * (j + .35) / n, f'n{i}.{j}') for j in range(n)] + [(L * 1.05, f'head{i}')]
    b.loft(f'n{i}.0', [(r[0] * L, r[1] * C, r[2] * C, r[3] * C) + tuple(r[4:]) for r in rows], k, bones=B); b.frame()
def tail(b, i, radii, k=.04, keep=0.):
    """radii along the bones, in body radii."""
    J = [f't{i}.{j}' for j in range(5) if f't{i}.{j}' in b.id]; n = len(J); P = [b.p(q) for q in J]; r = np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(radii)), radii) * b.body; b.cone(J[0], P[0] + (0, r[0] * 1.2, 0), r[0] * 1.1, P[1], r[1], k)
    for j in range(1, n - 1): b.cone(J[j], P[j], r[j], P[j + 1], r[j + 1], k * .6)
    return P
def mouth(b, i, y0, y1, z, wide, thick=.045, slope=0.):
    """A slit between the lips, back to the corner at y0. In the frame of the head."""
    m = (y0 + y1) / 2; b.ball(f'head{i}', (0, m, z + slope * (m - y0) / 2), (wide, (y1 - y0) / 2, thick), .02, turn=(math.degrees(math.atan(slope)), 0, 0), op='cut')
def in_head(b, i, pitch): R = b.R; return ((b.V - b.p(f'head{i}')) @ (spin((0, 0, -math.degrees(b.aside[i]))) @ spin((math.degrees(pitch), 0, 0)))) / b.skull
def head_at(b, i, pitch, size=1., reach=2.6):
    """Where the points are on a head: |x|, y, z in its own size, and how surely they belong to it (> 0)."""
    H = in_head(b, i, pitch) / size; return np.abs(H[:, 0]), H[:, 1], H[:, 2], np.minimum((b.W[:, [b.id[q] for q in (f'head{i}', f'jaw{i}') if q in b.id]].sum(1) - .55) * 2, reach - np.linalg.norm(b.V - b.p(f'head{i}'), axis=1) / b.skull / size)
def patch(b, i, pitch, size, reach, f, mat=None, color=None, mix=None):
    """A part of the skin of a head: f(x, y, z, noise) > 0."""
    def g(b): x, y, z, m = head_at(b, i, pitch, size, reach); return np.minimum(m, f(x, y, z, noise(b.V * 60, 5)))
    b.region(g, mat, color, mix)
def marks(b, kind, pat=.45, seed=1):
    """Stripes, spots, rosettes: darker hair, so that every coat has them. fawn: pale spots on a darker coat."""
    pat = pat ** 1.7; P = b.V; nb = ~on(b, *head_bones(b)); u = P[:, 1] + .35 * np.abs(P[:, 0]) + .035 * fbm(P * 7, 2, seed + 8); up = b.N[:, 2] > -.45; S = b.body / .16
    if kind == 'stripes': k = smooth(np.sin(u * 52 / S + 2.2 * noise(P * 5, 3)) + .35 * noise(P * 14, 4), .30, .62) * up; k = np.where(on(b, *leg_bones(b, ('knee', 'foot'))), smooth(np.sin(P[:, 2] * 62 / S + noise(P * 9, 2)), .35, .7), k)
    elif kind == 'spots': d = noise(P * 24 / S + 7, 6) * .75 + .35 * noise(P * 41 / S, 2); k = smooth(d, .20, .34) * up
    elif kind == 'fawn': d = noise(P * 21 / S + 7, 6); k = (1 - smooth(d, .30, .40)) * (b.N[:, 2] > -.2) * smooth(P[:, 2], b.leg * .75, b.leg * .95)
    else: a = np.abs(noise(P * 15 / S + 3, 6)); k = smooth(-np.abs(a - .16), -.07, -.03) * up
    b.color = b.color * (1 - (1 - pat) * k * np.where(nb, 1, .5))[:, None]
def not_ear(b): return np.where(b.reg == (b.regs.index('ear') if 'ear' in b.regs else -1), -1., 1.)
least = lambda *a: np.minimum.reduce(np.broadcast_arrays(*a)); most = lambda *a: np.maximum.reduce(np.broadcast_arrays(*a))
def on(b, *bones, least=.5): return b.W[:, [b.id[q] for q in bones if q in b.id]].sum(1) > least
def head_bones(b): return [q for i in range(b.heads) for q in (f'head{i}', f'jaw{i}')]
def leg_bones(b, parts=('hip', 'knee', 'foot')): return [f'{e}{c}.{p}' for e in 'FB' for c in 'lr' for p in parts]
def faces(b, where): return where[b.F].sum(1) >= 2
def inside(b, i, pitch, y0, z, wide=9., thick=.09, slope=0., color=GUM, least=.5):
    """Colors the slit of the mouth."""
    H = in_head(b, i, pitch); m = on(b, f'head{i}', f'jaw{i}', least=least) & (np.abs(H[:, 2] - z - slope * (H[:, 1] - y0)) < thick) & (H[:, 1] > y0 - .05) & (np.abs(H[:, 0]) < wide) & (np.abs(b.N[:, 2]) > .35); b.color[m] = color; b.fmat[faces(b, m)] = 'Skin'
def coat(b, back=.8, under=1., legs=.8, noise_=.10, seed=1, light=True, lightat=-.25, upto=.05, grain=8., belly=True, mat='FurShort', dirt=.1, warm=.03):
    """The usual colors: a darker back, a light belly and throat (of the material with @light)."""
    P, N = b.V, b.N; z = (P[:, 2] - b.y) / b.body; n = fbm(P * grain, 3, seed); back = back ** 2.7; legs = legs ** 2.6; c = back + (1 - back) * smooth(-z - .45 * N[:, 2] + .45 * n, -.95, .55); c = c * (1 - .28 * (1 - smooth(np.abs(P[:, 0]) + .012 * n, .012, .05)) * smooth(N[:, 2], .3, .8)) * (1 + .5 * noise_ * fbm(P * (58, 13, 30), 2, seed + 5)); L = on(b, *leg_bones(b, ('knee', 'foot'))); c = np.where(L, legs + (1 - legs) * smooth(P[:, 2] / b.leg + .2 * n, .2, .8), c) * (1 + noise_ * n) * (1 - dirt * smooth(-P[:, 2] / b.leg, -.2, 0)); b.color = np.stack([c, c * (1 - warm * (1 - c)), c * (1 - 2 * warm * (1 - c))], 1); b.fmat[:] = mat + '@coat'
    if light:
        def f(b): P, N = b.V, b.soft(); z = (P[:, 2] - b.y) / b.body; n = .45 * fbm(P * grain, 3, seed); w = lambda q: b.W[:, [b.id[x] for x in q if x in b.id]].sum(1); chest = np.minimum.reduce([upto - .2 - z, .62 - np.abs(N[:, 0]), (P[:, 1] - b.half * .8) * 4, N[:, 1] - .3 - .4 * n]); lg = w(leg_bones(b)); trunk = np.minimum(np.minimum(lightat - N[:, 2] - .30 * n, upto + .25 * n - z), .62 - lg); return np.minimum.reduce([np.maximum.reduce([trunk, np.minimum(chest, .62 - lg)]), .45 - w(head_bones(b)), .5 - w(leg_bones(b, ('foot',)))])
        b.region(f, mat + '@light', lambda P, N: np.clip(.92 + .1 * fbm(P * grain, 3, seed), 0, 1)[:, None] * under * np.ones(3))
    return n
def fur(b, zones, seed=3, node='body', mat='Beasts_Fur'):
    """zones: (which part, how many, long, wide, {…}). Parts: names of skin parts (body, head0, n0, Fr, t0) or a function(points, normals, part names)."""
    q = np.random.RandomState(seed); names = np.array(b.regs); fm = {}
    for f, m in zip(b.F, b.fmat):
        for v in f: fm[v] = m
    for zi, (where, count, long, wide, o) in enumerate(zones):
        kd = b.kd
        def dens(P, N):
            i = np.array([kd.find(Vector(x))[1] for x in P]); r = names[b.reg[i]]; return where(P, N, r).astype(float) if callable(where) else np.isin(r, [x for w in where.split() for x in ([w] if w not in ('legs', 'F', 'B') else [e + c for e in (w if w != 'legs' else 'FB') for c in 'lr'])]).astype(float)
        P, N, near = b.spots(dens, max(min(8, count), int(count * (.54 if count > 60 else .80))), seed + zi * 7); r = names[b.reg[near]]; D = np.zeros_like(P); g = np.array([0, 0, -1.])
        for i in range(len(P)):
            k = r[i]
            if k == 'body': D[i] = np.array((N[i][0] * .15, -1, 0)) + g * (.25 + .65 * (1 - abs(N[i][2])))
            elif k[0] == 'n': j = k[1:]; D[i] = -unit(b.p(f'head{j}') - b.p(f'n{j}.0')) + g * .55 + N[i] * .1
            elif k.startswith('head') or k == 'ear': D[i] = np.array((N[i][0] * .5, -1, -.25))
            elif k[0] == 't': j = k[1:]; J = [b.p(f't{j}.{x}') for x in range(5) if f't{j}.{x}' in b.id]; a = int(np.argmin([np.linalg.norm(P[i] - x) for x in J])); a = min(a, len(J) - 2); D[i] = unit(J[a + 1] - J[a]) + N[i] * .25
            else: D[i] = np.array((0, -.55, -1.))
        o = dict(o); d = o.pop('dir', None); flat = o.pop('flat', False); o = {'lift': .10, 'droop': .12, 'segs': 1, 'jitter': .16, 'root': .84, **o} if flat else o; D = D if d is None else np.array([d(P[i], N[i], D[i]) for i in range(len(P))]) if callable(d) else np.tile(d, (len(P), 1)); L = np.array([long(p) for p in P]) if callable(long) else long; slot = o.pop('slot', None); dark = o.pop('dark', 1.); col = b.color[near] * np.array(dark)
        ms = np.array([(fm.get(k, 'x@coat').split('@') + ['coat'])[1] for k in near]) if slot is None else np.array([slot] * len(P))
        for m in sorted(set(ms)):
            w = ms == m; L_ = L[w] if isinstance(L, np.ndarray) else L; b.locks(P[w], N[w], D[w], L_, wide, f'{mat}@{m}', color=np.clip(col[w] * (1.0 if slot is None else 1), 0, 1) if slot in (None, 'coat', 'light') else np.tile(dark, (w.sum(), 3)) if np.isscalar(dark) else None, seed=seed + zi, node=node, **{'segs': 1 if not callable(long) and long < .10 else 2, 'droop': .5, 'lift': .15, **o})
def pelt(b, count, long=.06, wide=.06, seed=3, legs=.35, more=None, head=0.):
    """Short fur all over the trunk, the neck and the thighs: small tufts that lie flat. legs: how much of it is on the legs, down to that part of their length."""
    fur(b, [(lambda P, N, r: (np.isin(r, ['body']) + np.array([x[0] == 'n' for x in r]) + np.isin(r, ['Fl', 'Fr', 'Bl', 'Br']) * (P[:, 2] > b.leg * legs) + head * np.array([x[:4] == 'head' for x in r]) * (P[:, 1] < b.p('head0')[1])) * (more(P, N, r) if more else 1.), int(count * .58), long * 1.10, wide * 1.24, dict(flat=True))], seed + 70)
def scars(b, lines, r=.006, amp=.006, color=(1.25, .85, .8)):
    """Old wounds: [(bone, points) …], cut before the skin is grown. Colored later by paint_scars."""
    b.scar = lines
    for bone, P in lines: b.line(bone, P, r, r * 1.6, op='groove', amp=amp)
def paint_scars(b, wide=.012, color=(.62, .40, .36)):
    for bone, P in getattr(b, 'scar', []):
        P = np.array(P); d = np.full(len(b.V), 9.)
        for i in range(len(P) - 1): a, e = P[i], P[i + 1] - P[i]; t = np.clip((b.V - a) @ e / (e @ e), 0, 1); d = np.minimum(d, np.linalg.norm(b.V - a - t[:, None] * e, axis=1))
        w = (1 - smooth(d, wide * .5, wide * 1.4))[:, None]; b.color = b.color * (1 - w) + np.array(color) * w
def saddle_z(b): return b.y + b.body * 1.04
