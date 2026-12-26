"""Paints Beasts_Fur: eight bands of hair on nothing. 0 to 3: tufts of fur; 4 to 7: long strands of manes and tails. Roots are at the top.
Also Beasts_Feather: eight feathers (0 to 3 long ones, 4 to 7 small ones), Beasts_Wing: the skin of a dragon's wing."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
def save(name, kind, a, data=False, q=88):
    h, w = a.shape[:2]; png = a.shape[2] == 4; o = bpy.data.images.new(kind, w, h, alpha=png); o.colorspace_settings.name = 'Non-Color' if data else 'sRGB'; b = np.ones((h, w, 4), np.float32); b[..., :a.shape[2]] = np.clip(a, 0, 1); o.pixels.foreach_set(b[::-1].ravel()); d = os.path.join(ASSETS, 'Materials', name); os.makedirs(d, exist_ok=True)
    s = bpy.context.scene; s.view_settings.view_transform = 'Raw' if data else 'Standard'; s.render.image_settings.file_format = 'PNG' if png else 'JPEG'; s.render.image_settings.color_mode = 'RGBA' if png else 'RGB'; s.render.image_settings.quality = q; s.render.image_settings.compression = 100; o.filepath_raw = os.path.join(d, kind + ('.png' if png else '.jpg')); o.file_format = 'PNG' if png else 'JPEG'; o.save(quality=q) if not png else o.save(); print('##', name, kind, os.path.getsize(o.filepath_raw) // 1024, 'KB')
def bumps(h, k): gy, gx = np.gradient(h); n = np.stack([-gx * k, gy * k, np.ones_like(h)], 2); return n / np.linalg.norm(n, axis=2, keepdims=True) * .5 + .5
def about(name, **k): json.dump({'meters': 1, **k}, open(os.path.join(ASSETS, 'Materials', name, 'material.json'), 'w'), indent=1)
def spread(c, a, times=24):
    """Colors flow out into the holes, so that no dark rim is seen."""
    c = c * (a > .3)[..., None]; w = (a > .3).astype(float)
    for _ in range(times):
        cs = sum(np.roll(c, d, x) for d, x in ((1, 0), (-1, 0), (1, 1), (-1, 1))); ws = sum(np.roll(w, d, x) for d, x in ((1, 0), (-1, 0), (1, 1), (-1, 1))); e = (w < .5) & (ws > 0); c[e] = cs[e] / ws[e][:, None]; w[e] = 1
    c[w < .5] = c[w > .5].mean(0); return c
def fur(W=1024, H=512):
    q = np.random.RandomState(7); A = np.zeros((H, W)); C = np.full((H, W), .6); Z = np.zeros((H, W)); B = W // 8; y = np.arange(H) / (H - 1); X = np.arange(W) + .5
    for s in range(8):
        long = s > 3; n = 58 if long else 64; x0 = s * B; cx = x0 + B / 2; lean = q.uniform(-.1, .1)
        for i in range(n):
            r = q.uniform(-1, 1); depth = i / n; end = q.uniform(.72, 1.) if long else (1 - .42 * abs(r) ** 1.5) * q.uniform(.6, 1.); wave = q.uniform(0, 6.3); am = q.uniform(.01, .05) if long else .02; focus = q.uniform(-.5, .5)
            xs = cx + B * .43 * (r * (1 - (.35 if long else .72) * (y / end) ** 1.4) + focus * .5 * (y / end) ** 2 * (1 if long else .5) + lean * y * 2 + am * np.sin(y * (7 if long else 4) + wave)); hw = B * (q.uniform(.012, .034) if long else q.uniform(.03, .06)) * np.sqrt(np.clip(1 - (y / end) ** (4 if long else 1.7), 0, 1)); tone = (.50 + .38 * depth) * q.uniform(.85, 1.12)
            lo = max(x0 + 1, 0); xx = X[lo:x0 + B - 1]; d = np.abs(xx[None] - xs[:, None]); cov = np.clip(hw[:, None] - d + .5, 0, 1) * (y < end)[:, None] * (hw[:, None] > .25); rd = np.clip(1 - (d / np.maximum(hw[:, None], .5)) ** 2, 0, 1); sl = (slice(None), slice(lo, x0 + B - 1)); t = tone * (.72 + .28 * rd) * (.80 + .2 * np.clip(y * 3, 0, 1))[:, None]; C[sl] = C[sl] * (1 - cov) + t * cov; Z[sl] = Z[sl] * (1 - cov) + (depth * 2.2 + rd * .9) * cov; A[sl] = np.maximum(A[sl], cov)
    for s in range(4): # the short tufts: closed at the root, then several points of different length
        x0 = s * B; sl = (slice(None), slice(x0, x0 + B)); a = np.zeros((H, B)); c_ = np.full((H, B), .80); z_ = np.zeros((H, B)); xx = np.arange(B) + .5; m = 7 + s % 2; order = q.permutation(m)
        for o_, k in enumerate(order):
            cx = B * (.10 + .80 * (k + .5) / m); end = q.uniform(.66, 1.) * (1 - .22 * abs((k + .5) / m * 2 - 1)); lean = q.uniform(-.09, .09) * B; tone = q.uniform(.92, 1.07)
            for i in range(26):
                r = q.uniform(-1, 1); e = end * (1 - .30 * abs(r)) * q.uniform(.86, 1.); w0 = B * .115; xs = cx + r * w0 * (1 - .92 * np.clip((y / end - .25) / .75, 0, 1) ** 1.2) + lean * y ** 1.5 + .012 * B * np.sin(y * 6 + k); hw = q.uniform(1.0, 2.1) * np.sqrt(np.clip(1 - (y / e) ** 3, 0, 1)); cov = np.clip(hw[:, None] - np.abs(xx[None] - xs[:, None]) + .5, 0, 1) * (y < e)[:, None] * (hw[:, None] > .3)
                cov *= (xx[None] > 2) & (xx[None] < B - 2); rd = np.clip(1 - (np.abs(xx[None] - xs[:, None]) / np.maximum(hw[:, None], .5)) ** 2, 0, 1); t = tone * (.60 + .34 * q.uniform(0, 1) ** .5) * (.88 + .12 * rd); c_ = c_ * (1 - cov) + t * cov; z_ = z_ * (1 - cov) + (o_ * .5 + i * .03 + rd * .8) * cov; a = np.maximum(a, cov)
        body = np.clip((.40 - y) * 40, 0, 1)[:, None] * np.clip((np.minimum(xx, B - xx) - 5 - 14 * np.clip(1 - y * 9, 0, 1)[:, None]) / 2, 0, 1); a = np.maximum(a, body); A[sl] = a; C[sl] = c_; Z[sl] = z_
    C[:, 4 * B:] = np.clip(C[:, 4 * B:] * 1.17, 0, 1)
    c = spread(np.repeat(C[..., None], 3, 2), A); save('Beasts_Fur', 'Color', np.concatenate([c, A[..., None]], 2)); save('Beasts_Fur', 'Normal', bumps(Z, 1.0), True); rough = .62 + .25 * (1 - C); save('Beasts_Fur', 'ORM', np.stack([np.clip(.55 + .5 * C, 0, 1), rough, np.zeros_like(C)], 2), True, 80); about('Beasts_Fur', tintable=True, alphaTest=True, doubleSided=True)
def feather(W=1024, H=512):
    q = np.random.RandomState(3); A = np.zeros((H, W)); C = np.full((H, W), .6); Z = np.zeros((H, W)); B = W // 8; y = np.arange(H) / (H - 1)
    for s in range(8):
        small = s > 3; cx = (s + .5) * B; bend = q.uniform(-.06, .06); x = (np.arange(s * B, (s + 1) * B) + .5 - cx)[None] / (B / 2) - bend * np.sin(y * 3)[:, None]; e = np.clip((y - .97) / .03, 0, 1)
        prof = (np.clip(y / .1, 0, 1) ** .7 * (1 - np.clip((y - .72) / .28, 0, 1) ** 2.2) ** .5 if not small else np.clip(y / .2, 0, 1) ** .6 * (1 - np.clip((y - .5) / .49, 0, 1) ** 2) ** .5) * .93; left = prof * (.8 if not small else 1); hw = np.where(x < 0, left[:, None], prof[:, None]); u = np.abs(x) / np.maximum(hw, 1e-3); ph = y[:, None] * (H / 5.5) - np.abs(x) * (13 if not small else 9) # the barbs run to the tip
        barb = .5 + .5 * np.sin(ph * math.tau / 1.6); cuts = np.zeros_like(x)
        for _ in range(5): yy = q.uniform(.3, .95); sd = q.choice([-1, 1]); w = q.uniform(.004, .012); line = y[:, None] - np.abs(x) * .22 - yy; cuts = np.maximum(cuts, (np.sign(x) == sd) * (np.abs(line) < w * u) * (u > .25))
        a = np.clip((1 - u) * 30, 0, 1) * (1 - cuts); a = np.where((np.abs(x) < .035) & (y[:, None] < .985), 1, a) # the shaft
        sh = np.clip(1 - np.abs(x) / .045, 0, 1); t = (.62 + .1 * barb + .14 * (1 - u) + .1 * np.sin(y[:, None] * 9 + s) * .5) * (1 - .2 * np.clip((y[:, None] - .8) / .2, 0, 1)); t = t * (1 - .0 * sh) + .22 * sh; sl = (slice(None), slice(s * B, (s + 1) * B)); C[sl] = t; A[sl] = a; Z[sl] = barb * .5 + sh * 2.5 + (1 - u) * 3
    c = spread(np.repeat(C[..., None], 3, 2), A); save('Beasts_Feather', 'Color', np.concatenate([c, A[..., None]], 2)); save('Beasts_Feather', 'Normal', bumps(Z, .8), True); save('Beasts_Feather', 'ORM', np.stack([np.ones_like(C), np.full_like(C, .62), np.zeros_like(C)], 2), True, 70); about('Beasts_Feather', tintable=True, alphaTest=True, doubleSided=True)
def wing(N=768):
    """Thin skin with veins and folds; repeats. One meter."""
    y, x = np.mgrid[0:N, 0:N] / N; P = np.stack([x.ravel() * 4, y.ravel() * 4, np.zeros(N * N) + .5], 1); w = lambda k: (4 * k, 4 * k, 4 * k); f1 = fbm(P, 5, 1, wrap=w(1)); f2 = fbm(P * 2, 4, 9, wrap=w(2)); f3 = fbm(P * 8, 3, 17, wrap=w(8)); v1 = np.exp(-np.abs(f1 + .15 * f2) * 34); v2 = np.exp(-np.abs(f2 + .1 * f3) * 26) * .6; veins = np.maximum(v1, v2).reshape(N, N); f3 = f3.reshape(N, N); f1 = f1.reshape(N, N); wr = np.sin((x * 14 + f1 * 1.5) * math.tau).reshape(N, N)
    h = veins * 2.2 + f3 * 1.1 + wr * .5; t = .74 + .07 * f1 + .06 * f3 - .2 * veins; c = np.stack([t, t * (.97 - .1 * veins), t * (.94 - .12 * veins)], 2); save('Beasts_Wing', 'Color', c); save('Beasts_Wing', 'Normal', bumps(h, 1.2), True); save('Beasts_Wing', 'ORM', np.stack([1 - .25 * veins, .55 + .1 * f3 + .1 * veins, np.zeros_like(t)], 2), True, 80); about('Beasts_Wing', tintable=True, doubleSided=True)
if __name__ == '__main__':
    reset()
    for a in ARGS or ['fur', 'feather', 'wing']: globals()[a]()
