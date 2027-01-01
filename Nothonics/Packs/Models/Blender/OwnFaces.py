"""The one picture that all heads of People_OwnHeads.py share: bl.sh OwnFaces.py [2048], then node materials.cjs
Color, Normal and ORM of pale skin with nothing on it that a person can choose: no brows, freckles, stubble or paint. Tufts and
Smooth are for drawn art styles, as DrawnFaces.py explains them. Everything is painted onto the mean face of the net; the
places of lids, lips and nose are the same for every head, so it fits them all."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PeopleOwn import *
from People_Heads import skin_mean
from DrawnFaces import along, unit, simpler, REACH, places
from People_OwnHeads import own_uv, marks_for_program

def save(name, kind, A, data=False, png=False, quality=95):
    d = os.path.join(ASSETS, 'Materials', name); os.makedirs(d, exist_ok=True); h, w = A.shape[:2]; im = bpy.data.images.new('s', w, h, is_data=data); im.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; im.pixels.foreach_set(np.concatenate([A, np.ones((h, w, 1))], 2).astype(np.float32).ravel()); im.filepath_raw = os.path.join(d, kind + ('.png' if png else '.jpg')); im.file_format = 'PNG' if png else 'JPEG'; im.save() if png else im.save(quality=quality); bpy.data.images.remove(im); print(f'## {name}: {kind} {os.path.getsize(os.path.join(d, kind + (".png" if png else ".jpg"))) // 1024} KB', flush=True)
def filled(A, known):
    """Colors for the points of the picture that no part of the head uses: those of the nearest ones."""
    A = A.copy(); k = known.copy()
    for _ in range(64):
        if k.all(): break
        s = np.zeros_like(A); c = np.zeros(k.shape)
        for d, a in ((1, 0), (-1, 0), (1, 1), (-1, 1)): r = np.roll(k, d, a); s += np.roll(A, d, a) * r[..., None]; c += r
        new_ = ~k & (c > 0); A[new_] = s[new_] / c[new_][:, None]; k |= new_
    A[~k] = A[known].mean(0); return A
def shade_of(F, P, N, steps=((.0025, .45), (.007, .35), (.018, .25))):
    a = np.ones(len(P))
    for t, k in steps: a -= .75 * k * np.clip((t - F(P + N * t)) / t, 0, 1)
    return np.clip(a, 0, 1)
def heights(q, p, L):
    """Pores and the fine lines of the lips, in meters. Little of it: what a face is like its shape and its colors say."""
    x, y, z = p.T; ax = np.abs(x); t, zm, hi, lo = lip_lines(q, ax); lip = smooth(z, lo - .0005, lo + .001) * smooth(z, hi + .0005, hi - .001) * smooth(ax, L['mw'], L['mw'] * .85) * smooth(y, .06, .075)
    front = smooth(y, .0, .05) * smooth(z, -.005, .01); o = .00007 * np.sin(x * 2300 * (1 + .1 * noise(p * 60, 5)) + 3 * noise(p * 90, 5)) * lip * smooth(np.abs(z - zm), .0002, .0025)
    pore = np.clip(noise(p * 620, 4) - .25, 0, 1); o -= .00008 * pore * (1 - lip) * front * (.3 + .9 * np.exp(-((ax / .026) ** 2 + ((z - .070) / .022) ** 2))); return o + .00002 * fbm(p * 330, 2, 31) * (1 - lip) * front
def colors(q, P, N, F, L):
    """What a painter adds to skin: shade in the hollows, warm tones where blood is near, light on what stands out. To be multiplied with the color of skin; at the neck it is none."""
    p = P - HO; x, y, z = p.T; ax = np.abs(x); C = np.ones((len(p), 3)); S = np.stack([ax, y, z], 1); g = lambda c, r: np.exp(-(((S - c) / r) ** 2).sum(1)); front = smooth(y, .0, .045); Q = nose_points(q); E = L['E']; n = fbm(p * 40, 3, 7); R = L['lid']
    by = lambda m_, c: C.__imul__(1 + np.clip(m_, 0, 1)[:, None] * (np.array(c) - 1)); spot = lambda x0, z0, sx, sz, turn=0.: np.exp(-.5 * (((ax - x0) * math.cos(turn) + (z - z0) * math.sin(turn)) / sx) ** 2 - .5 * ((-(ax - x0) * math.sin(turn) + (z - z0) * math.cos(turn)) / sz) ** 2) * front
    SHADE = (.60, .40, .33); WARM = (1.02, .70, .62); DEEP = (.34, .17, .13)
    C *= (1 + .018 * fbm(p * 24, 3, 2))[:, None]
    # Planes: temples, below the cheekbones, sides of the jaw, below it
    by(.13 * spot(.060, .128, .010, .020), SHADE); h_ = lambda z_: float(height(q, z_)); by(.10 * spot(.048, h_(.060), .014, .0075, .75), SHADE); by(.08 * spot(.034, h_(.022), .012, .006, .6), SHADE); by(.10 * smooth(z, .150, .178) * front, SHADE)
    under = smooth(z, L['cz'] - .0065, L['cz'] - .0180) * smooth(z, -.062, -.012) * smooth(y, -.03, .03); by(.55 * under * smooth(ax, .056, .022), SHADE)
    # Sockets: deepest between the nose and the inner corner, soft up to the brow, and a fold over the lid
    u, v, d = eye_uv(q, S); lu, ll = lid_lines(q, u); near = smooth(np.linalg.norm(d, axis=1), R * 1.55, R * 1.20) * (d[:, 1] > .002); f = fold_over(q, u); across = smooth(np.abs(u - .06), 1.32, .95); over = v - lu; below = ll - v
    by(.44 * spot(.0165, E[2] + .0075, .0050, .0070, .15), SHADE); by(.26 * spot(E[0] + .002, E[2] + .0125, .0150, .0045, .12), SHADE); by(.22 * spot(E[0] + .020, E[2] + .003, .0070, .0070, .6), SHADE)
    by(near * across * np.exp(-((over - f) / .0011) ** 2) * .62, DEEP); by(near * across * np.exp(-((over - f) / .0026) ** 2) * .30, SHADE); by(near * across * smooth(over, f, .0) * (over > -.001) * (.26 + .30 * smooth(u, -.3, 1.)), SHADE) # the fold, and the lid below it
    by(near * across * np.exp(-((below - .0030) / .0022) ** 2) * .13 * smooth(u, -1., .6), SHADE); by(near * smooth(np.abs(u + 1.03), .13, .03) * smooth(np.abs(v), .004, .001) * .6, (1., .58, .54))
    rim = near * smooth(np.abs(u), 1.04, .9); by(rim * smooth(below, .0009, .0001) * (below > -.003) * .35, (1., .66, .60))
    # Nose: its sides, the wings, and the shade that it throws
    w = Q['wing']; h = Q['hole']; side = np.interp(z, [w[2], w[2] + .012, Q['mid'][2], Q['root'][2]], [.0125, .0105, .0092, .0098]); up = smooth(z, w[2] - .002, w[2] + .010) * smooth(z, Q['root'][2] + .012, Q['root'][2] - .004); by(.34 * np.exp(-((ax - side) / .0036) ** 2) * up * front, SHADE)
    by(.16 * spot(w[0] * 1.02, w[2] + .002, .0034, .0060), SHADE); by(.52 * spot(w[0] * 1.05, w[2] + .0000, .0011, .0042, -.25), DEEP)
    by(1.6 * g((h[0], h[1], h[2] + .0010), (.0038, .0066, .0034)), (.34, .15, .12)); by(.60 * spot(0, Q['base'][2] - .0022, w[0] * .62, .0032), SHADE); by(.16 * spot(0, Q['base'][2] - .006, .0026, .0050), SHADE)
    by(.55 * g((0, Q['tip'][1], Q['tip'][2]), (.012, .016, .010)), (1.02, .82, .77))
    # Lips, soft at their edge, darker above, with a line where they meet and a shade below
    t, zm, hi, lo = lip_lines(q, ax); mw = L['mw']; lip = smooth(z, lo - .0008, lo + .0009) * smooth(z, hi + .0007, hi - .0008) * smooth(ax, mw * 1.02, mw * .93) * smooth(y, .066, .078); upper = smooth(z, zm - .0004, zm + .0004)
    by(lip * .86, np.array([.90, .52, .50])); by(lip * upper * .30, (.80, .66, .66)); by(lip * np.exp(-((z - (zm + lo) / 2) / .0019) ** 2) * (1 - upper) * smooth(ax, mw * .62, 0) * .8, (1.12, 1.16, 1.15)); by(smooth(ax, mw * 1.06, mw * .9) * np.exp(-(np.abs(z - zm) / .0009) ** 2) * .75 * smooth(y, .066, .078), (.36, .17, .16)); by(.45 * spot(mw + .0006, zm.min() + .0002, .0022, .0018), DEEP)
    by(.40 * np.exp(-((z - (lo - .0042)) / .0030) ** 2) * smooth(ax, mw * .85, mw * .1) * smooth(y, .066, .078), SHADE)
    # Blood: cheeks, chin
    by(.52 * g((.040, .068, h_(.071)), (.019, .032, .014)) * (.9 + .25 * n), (1.03, .72, .66)); by(.25 * g((0, .09, L['cz']), (.014, .02, .010)), (1.02, .84, .79))
    # Light on the bridge, the tip, the cheekbones, the brow bone and the chin
    LIGHT = (1.085, 1.10, 1.11); by(.9 * np.exp(-(ax / .0030) ** 2) * smooth(z, w[2] + .004, w[2] + .012) * smooth(z, .124, .108) * front, LIGHT); by(.9 * spot(.0385, h_(.0905), .0110, .0036, .20), LIGHT); by(.6 * spot(0, .143, .020, .012), LIGHT); by(.6 * spot(0, L['cz'] + .003, .008, .005), LIGHT); by(.6 * spot(.041, E[2] + .0165, .008, .0026, -.2), LIGHT)
    calm = smooth(z + .25 * y, -.066, -.030)[:, None]; C = 1 + (C - 1) * calm; rough = .50 + .03 * n - .17 * lip - .06 * g((0, .115, .080), (.010, .02, .03)); rough = .58 + (rough - .58) * calm[:, 0]; return np.clip(C, .01, 1.3), np.clip(rough, .25, .85)
def drawing(q, P, L):
    """Lines that stay when the face is far away, as distances (DrawnFaces.py): the lids, the line between the lips, the holes of the nose. Blue: over a half a blush, below it the brow."""
    p = P - HO; x, y, z = p.T; ax = np.abs(x); A = np.stack([ax, z], 1); S = np.stack([ax, y, z], 1); front = y > .030; ink = np.full(len(p), -1.); N = nose_points(q)
    def line(d, half, on=True): ink[:] = np.where(front & on, np.maximum(ink, half - d), ink)
    u, v, d = eye_uv(q, S); up, lo = lid_lines(q, u); near = (np.linalg.norm(d, axis=1) < np.where(u < 0, L['lid'] + .0012, L['lid'] * 1.5)) & (d[:, 1] > -.004); over = np.interp(u, [-.98, -.75, -.2, .5, 1.00, 1.12, 1.26], [.0003, .0010, .0017, .0023, .0025, .0015, .0001]); wing = np.where(u > .97, (u - .97) * .0085, 0.)
    line(np.where((u > -1.) & (u < 1.27), np.maximum(v - np.where(u > .97, 0, up) - wing - over, np.where(u > .97, 0, lo) + wing * .5 - .0006 + np.where(u < .97, (up - lo) * .8 * smooth(-u, .35, .75), 0) - v), 9), 0, near); line(np.where((u > -.2) & (u < 1.03), np.abs(v - lo + .0002), 9), .00042 * smooth(u, -.2, .6), near)
    line(np.where(y > N['base'][1] - .012, np.linalg.norm((S - N['hole'] - [0, 0, .0004]) * [1, .45, 1.45], axis=1), 9), .0020)
    t, zm, hi, low = lip_lines(q, ax); mw = L['mw']; line(np.where((ax < mw * 1.03) & (y > .06), np.abs(z - zm), 9), np.interp(ax / mw, [0, .3, .8, .97, 1.03], [.00040, .00030, .00030, .00045, .0001]))
    lips = np.where((y > .055) & (ax < mw * 1.3), np.minimum(np.minimum(hi - z, z - low), (mw - ax) * .8), -1.); g = lambda c, r: np.exp(-(((S - c) / r) ** 2).sum(1)); blush = np.clip(.75 * g((.040, .068, float(height(q, .070))), (.016, .030, .012)) + .35 * g((0, N['tip'][1], N['tip'][2]), (.012, .014, .010)), 0, 1)
    b = brow_line(q); m = np.interp(ax, b[:, 0], b[:, 2]); w = np.interp(ax, b[:, 0], b[:, 3]); end = np.maximum(np.maximum(b[0, 0] - ax, ax - b[-1, 0]), 0); brow = np.clip(1 - np.hypot(z - m, end * .8) / (w * 1.9 + .0006), 0, 1) * front; return np.stack([np.clip(.5 + ink / REACH, 0, 1), np.clip(.5 + lips / REACH, 0, 1), np.where(brow > 0, .5 - .5 * brow, .5 + .5 * blush)], 1)

def chart():
    """Where things are in the picture, for those who paint on it: FaceChart in Head.h."""
    reset(); q = MEAN; F = visage(q); m = marks_for_program(q, None, None, F, False); P = lambda a: np.array([[p[0], -p[2], p[1]] for p in np.atleast_2d(a)]); U = lambda A: [f'{{{u:.4f}f, {1 - v:.4f}f}}' for u, v in head_uv(np.atleast_2d(A) + HO, 1.)]; u = np.linspace(-1, 1, 9); up, lo = lid_lines(q, u); R = lm(q)['lid']; row = lambda A: '{' + ', '.join(U(A)) + '}'
    a, b = head_uv(np.array([[0, .1, .08], [.01, .1, .08]]) + HO, 1.); c, d = head_uv(np.array([[0, .1, .06], [0, .1, .10]]) + HO, 1.); f = 1.06
    L_ = [row(on_ball(q, u, up, R)), row(on_ball(q, u, lo, R)), row(on_ball(q, u, up + fold_over(q, u), R))] + [row(P(m[k])) for k in ('brow', 'lips', 'lipTop', 'lipLow')] + [U(P(m[k]))[0] for k in ('noseRoot', 'noseBridge', 'noseTip', 'noseBase', 'wing', 'nostril', 'chin', 'cheekbone', 'cheek', 'temple', 'ear', 'hairline', 'jaw')] + [f'{{{.01 * f / abs(b[0] - a[0]):.4f}f, {.04 * f / abs(d[1] - c[1]):.4f}f}}']
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Source', 'People', 'Chart.inl'), 'w', newline='\n').write('// Made by Blender/OwnFaces.py: FaceChart in Head.h\nconst FaceChart kFaceChart = {\n    ' + ',\n    '.join(L_) + '};\n'); print('## chart')
def paint_all(S=1024, name='People_FaceOwn'):
    reset(); q = MEAN; own = the_net(); F = visage(q); L = lm(q); V, T, _ = own.V, own.T, 0; U = own_uv(own); V2, T2, back, side = mirrored_mesh(V, T, own.mid); u = U[back].copy(); left = side < 0; u[left, 0] = 1 - u[left, 0]
    # The seam behind the head lies in the middle of the left half's triangles: give those their own points
    seam = np.abs(V2[:, 0]) < 1e-7; T3 = T2.copy(); more = {}; half = V2[T2].mean(1)[:, 0] < 0; Vx, ux = [V2], [u]; n = len(V2)
    for i in np.nonzero(half & seam[T2].any(1))[0]:
        for k in range(3):
            v = int(T2[i, k])
            if seam[v]:
                if v not in more: more[v] = n; n += 1; Vx.append(V2[v:v + 1]); ux.append([[1 - u[v, 0], u[v, 1]]])
                T3[i, k] = more[v]
    Vx, ux = np.concatenate(Vx), np.concatenate(ux); Nx = geometry_normals(Vx, T3, np.unique(np.round(Vx, 6), axis=0, return_inverse=True)[1].ravel()); W = places(np.concatenate([Vx, Nx], 1), ux, T3, S); k = np.isfinite(W[..., 0]); P = W[k][:, :3] + HO
    for _ in range(2): P = P - F(P)[:, None] * unit(W[k][:, 3:])
    N = F.grad(P, .0009); C, R = colors(q, P, N, F, L); print('##', int(k.sum()), 'points', flush=True)
    # Inside of the opening of an eye: the edges of the lids, dark above where the lashes grow, moist below
    gy, gx = np.mgrid[0:S, 0:S]; X_ = np.stack([(gx.ravel() + .5) / S, (gy.ravel() + .5) / S], 1); rim = U[own.net.at['rim']]; c0, c1 = rim[0], rim[len(rim) // 2]; eyes_ = []
    for mirror in (False, True): r_ = rim * [-1, 1] + [1, 0] if mirror else rim; p_ = X_ * [-1, 1] + [1, 0] if mirror else X_; in_ = polygon(r_, X_); line_ = c0[1] + (p_[:, 0] - c0[0]) / (c1[0] - c0[0]) * (c1[1] - c0[1]); eyes_.append((in_.reshape(S, S), (p_[:, 1] > line_).reshape(S, S)))
    base = np.array([.76, .70, .66]); # what PersonSkin.slang takes for plain skin, on the body too
    srgb = lambda x: np.where(x < .0031308, x * 12.92, 1.055 * np.maximum(x, 1e-9) ** (1 / 2.4) - .055); full = lambda A, w=3: (lambda B: (B.__setitem__(k, A), filled(B, k))[1])(np.zeros((S, S, w)))
    A_ = full(C)
    for in_, up_ in eyes_: A_[in_ & up_] = [.42, .25, .22]; A_[in_ & ~up_] = [.90, .55, .50]
    save(name, 'Color', srgb(np.clip(A_ * base, 0, 1))); save(name, 'ORM', np.stack([np.ones((S, S)), full(R[:, None], 1)[..., 0], np.zeros((S, S))], 2), True)
    Hh = full(heights(q, P - HO, L)[:, None], 1)[..., 0]; X = full(P); dx = np.linalg.norm(np.roll(X, -1, 1) - np.roll(X, 1, 1), axis=2); dy = np.linalg.norm(np.roll(X, -1, 0) - np.roll(X, 1, 0), axis=2); gx = (np.roll(Hh, -1, 1) - np.roll(Hh, 1, 1)) / np.clip(dx, 2e-4, .02); gy = (np.roll(Hh, -1, 0) - np.roll(Hh, 1, 0)) / np.clip(dy, 2e-4, .02); n_ = unit(np.stack([-gx, -gy, np.ones_like(gx)], 2)); n_[~k] = [0, 0, 1]; save(name, 'Normal', .5 + .5 * n_, True)
    R_ = np.zeros((S, S, 3)); R_[..., 2] = .5; R_[k] = drawing(q, P, L); R_[eyes_[0][0] | eyes_[1][0]] = [0, 0, .5]; save(name, 'Tufts', np.round(R_ * 127) / 127, True, True)
    Z = places(simpler(Vx + HO, Nx, ux, T3), ux, T3, 512); k5 = np.isfinite(Z[..., 0]); z = Z[k5]; a, t, g = unit(z[:, :3]), z[:, 3:6], unit(z[:, 6:]); t = unit(t - a * (t * a).sum(1)[:, None]); b = np.cross(a, t); Mm = np.ones((512, 512, 3)) * [.5, .5, 1]; Mm[k5] = .5 + .5 * np.stack([(g * t).sum(1), (g * b).sum(1), np.maximum((g * a).sum(1), 0)], 1); save(name, 'Smooth', np.round(Mm * 255) / 255, True, True)
    json.dump({'meters': 1, 'tintable': True, 'drawn': 'skin'}, open(os.path.join(ASSETS, 'Materials', name, 'material.json'), 'w'), indent=1)
if __name__ == '__main__':
    chart()
    if ARGS != ['chart']: paint_all(int(ARGS[0]) if ARGS else 1024)
