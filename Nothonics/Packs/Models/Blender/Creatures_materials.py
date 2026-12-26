"""Pictures of this group's own: wet flesh of mouths, fins between rays, leaves in clumps, ragged cloth, webbed wings, feathers, flames, paper."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *
N = 512; v, u = np.mgrid[0:N, 0:N] / N; v = 1 - v  # u to the right, v upwards
P3 = lambda k, z=0.: np.stack([u.ravel() * k, v.ravel() * k, np.full(N * N, z)], 1)
def tile(k, o=4, s=0): return fbm(P3(k), o, s, wrap=(k, k, 1024)).reshape(N, N)
def write(name, color, height, rough, alpha=None, strength=2., occ=None, **info):
    """height: in pixels. The normals come from it."""
    f = os.path.join(ASSETS, 'Materials', name); os.makedirs(f, exist_ok=True); gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / 2 * strength; gy = -(np.roll(height, -1, 0) - np.roll(height, 1, 0)) / 2 * strength; n = np.stack([-gx, -gy, np.ones_like(gx)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); o = np.clip(1 + (height - height.mean()) * .03, .4, 1) if occ is None else occ
    def save(kind, a, png=False):
        a = np.clip(a, 0, 1); im = bpy.data.images.new(kind, N, N, alpha=png); im.colorspace_settings.name = 'Non-Color'; px = np.ones((N, N, 4), np.float32); px[..., :a.shape[-1]] = a[::-1]; im.pixels.foreach_set(px.ravel()); s = bpy.context.scene.render.image_settings; im.file_format = 'PNG' if png else 'JPEG'; im.filepath_raw = os.path.join(f, kind + ('.png' if png else '.jpg')); im.save(quality=88)
    color = np.broadcast_to(np.asarray(color, float), (N, N, 3)); save('Color', color if alpha is None else np.concatenate([color, alpha[..., None]], -1), alpha is not None); save('Normal', n * .5 + .5); save('ORM', np.stack([o, np.clip(np.broadcast_to(rough, (N, N)), 0, 1), np.zeros((N, N))], -1)); json.dump(info, open(os.path.join(f, 'material.json'), 'w'), indent=1); print('##', name, flush=True)
def flesh():
    h = tile(6, 5, 1); veins = np.exp(-(tile(5, 4, 9) / .05) ** 2); folds = np.sin((v * 9 + .6 * tile(3, 3, 4)) * math.tau); c = np.array([.50, .13, .13]) * (1 + .45 * h[..., None] + .12 * folds[..., None]) - veins[..., None] * [.12, .09, .05]; write('Creatures_Flesh', c, h * 5 + folds * 2.2 + veins * 2, .28 + .12 * h, meters=.5)
def fin():
    r = 5; x = (u * r) % 1; ray = np.exp(-((x - .5) / .07) ** 2); edge = .9 + .06 * np.cos((u * r - .5) * math.tau) + .035 * noise(P3(17), 3, (17, 17, 9)).reshape(N, N); g = tile(9, 4, 3); hole = (tile(7, 3, 12) > .42) & (v > .45); a = ((v < edge) & ~hole).astype(float); vein = np.exp(-(np.abs(((u * r * 4 + v * 5 * np.sign(x - .5)) % 1) - .5) / .08) ** 2) * .4
    c = np.clip(.62 + .2 * g + .28 * ray - .35 * v ** 3 + .1 * vein, 0, 1); write('Creatures_Fin', np.repeat(c[..., None], 3, -1) * [1, .98, .95], ray * 9 + vein * 3 + g * 2, .5, a, meters=1, tintable=True, alphaTest=.5, doubleSided=True)
def wing():
    g = tile(8, 5, 3); vein = np.exp(-(tile(5, 4, 21) / .035) ** 2) + .6 * np.exp(-(tile(11, 3, 5) / .05) ** 2); wr = np.sin((u * 16 + tile(3, 3, 8) * 2.4) * math.tau) * .5; edge = 1 - (.03 + .05 * np.abs(noise(P3(9), 5).reshape(N, N))) * (np.abs(noise(P3(5, 3), 6).reshape(N, N)) > .12); hole = (tile(6, 3, 30) > .5) & (v > .55); a = ((v < edge) & ~hole).astype(float); c = np.clip(.74 + .22 * g - .26 * vein + .06 * wr - .12 * v ** 2, 0, 1); write('Creatures_Wing', np.repeat(c[..., None], 3, -1) * [1, .97, .94], wr * 3 + vein * 4 + g * 3, .55, a, meters=1, tintable=True, alphaTest=.5, doubleSided=True)
def leaves():
    q = np.random.RandomState(4); a = np.zeros((N, N)); c = np.zeros((N, N)); h = np.zeros((N, N)); st = [(.5, 0, .5, .9)]; tw = np.exp(-(np.abs(u - .5 - .03 * np.sin(v * 7)) / .008) ** 2) * (v < .85); a = np.maximum(a, tw > .4); c[tw > .4] = .35
    for i in range(46):
        t = (i / 46); y0 = .04 + .8 * t; m = 1 if i % 2 else -1; an = m * q.uniform(.5, 1.25) * (1 - .5 * t); L = q.uniform(.17, .27) * (1.1 - .35 * t); x0 = .5 + .03 * math.sin(y0 * 7) + m * q.uniform(0, .17) * (1 - t); d = (math.sin(an), math.cos(an)); px, py = u - x0, v - y0; s = (px * d[0] + py * d[1]) / L; w = (px * d[1] - py * d[0]) / L; wd = .23 * np.sin(np.clip(s, 0, 1) ** .8 * math.pi) * (1 + .1 * np.sin(s * 40)); inside = (s > 0) & (s < 1) & (np.abs(w) < wd); tone = q.uniform(.62, 1.); mid = np.exp(-(w / .018) ** 2); side = np.exp(-((((s * 6 - np.abs(w) * 9) % 1) - .5) / .1) ** 2); c = np.where(inside, tone * (.82 + .25 * np.abs(w) / .23 + .18 * mid - .08 * side + .1 * np.sign(w)), c); h = np.where(inside, 5 + 6 * mid - 14 * np.abs(w) + i * .1, h); a = np.where(inside, 1, a)
    write('Creatures_Leaves', np.repeat(np.clip(c, 0, 1)[..., None], 3, -1) * [.96, 1, .82], h, .7, a, 1., meters=1, tintable=True, alphaTest=.45, doubleSided=True)
def rag():
    g = tile(6, 4, 2); weave = np.sin(u * N * math.pi / 2.5) * np.sin(v * N * math.pi / 2.5); n = noise(P3(14), 3, (14, 14, 7)).reshape(N, N); long = noise(np.stack([u.ravel() * 9, v.ravel() * 1.5, u.ravel() * 0], 1), 7, (9, 99, 99)).reshape(N, N); edge = .74 + .22 * long + .05 * n; hole = (tile(5, 3, 8) + .35 * v > .62); fr = np.sin(u * 190 + 3 * n) > .2; a = ((v < edge - .05) | ((v < edge + .06) & fr)) & ~hole; fold = np.sin((u * 5 + .5 * tile(2, 3, 5)) * math.tau); c = np.clip(.72 + .2 * g + .07 * weave + .1 * fold - .3 * np.clip(v - .4, 0, 1), 0, 1); write('Creatures_Rag', np.repeat(c[..., None], 3, -1), fold * 5 + weave * .8 + g * 3, .92, a.astype(float), meters=1, tintable=True, alphaTest=.5, doubleSided=True)
def feather(name='Creatures_Feather', more={'tintable': True}):
    x = u - .5; tip = .97; sh = .44 * np.minimum(1, (v / .12)) ** .6 * np.sqrt(np.clip(1 - np.clip((v - .55) / .42, 0, 1) ** 2.2, 0, 1)); k = (v * 34 - np.abs(x) * 26); barb = np.sin(k * math.tau * 1.5); notch = np.zeros((N, N), bool)
    for y0, s, d in ((.34, 1, .2), (.52, -1, .26), (.7, 1, .22), (.82, -1, .18), (.2, -1, .12)): notch |= (np.sign(x) == s) & (np.abs(v - y0 - (np.abs(x)) * .9) < .012 + .03 * np.abs(x)) & (np.abs(x) > .44 - d)
    a = (np.abs(x) < sh) & ~notch; sha = np.exp(-(x / (.02 * (1.2 - v))) ** 2); c = np.clip(.8 + .06 * barb - .22 * np.abs(x) - .3 * np.clip(v - .7, 0, 1) + .12 * sha + .06 * tile(5, 3, 1) - .22 * (np.sin(v * 5.2 * math.tau) > .72) * (v > .2), 0, 1); write(name, np.repeat(c[..., None], 3, -1), barb * .8 + sha * 9 - np.abs(x) * 26, .6, (a | (sha > .4) & (v < .96)).astype(float), meters=1, **more, alphaTest=.5, doubleSided=True)
def flame(name='Creatures_Flame', hue=(1.25, 1., 1.), glow=(1, 1, 1), tint=True):
    w = noise(np.stack([u.ravel() * 3, v.ravel() * 2.2, u.ravel() * 0], 1), 3).reshape(N, N) * .1 * v + .05 * np.sin(v * 9) * v; x = np.abs(u - .5 - w); body = .4 * (np.sin(np.clip(v, 0, 1) ** .7 * math.pi) ** .8) * (1 - v * .35) + .05 * noise(np.stack([u.ravel() * 11, v.ravel() * 5, u.ravel() * 0], 1), 8).reshape(N, N) * v; t = np.clip(1 - x / np.maximum(body, 1e-3), 0, 1); tongues = noise(np.stack([u.ravel() * 9 + w.ravel() * 20, v.ravel() * 2.6, u.ravel() * 0], 1), 5).reshape(N, N); a = (t > .05) & (tongues < 1.05 - .95 * v ** 1.6); c = np.clip(.42 + .75 * t ** .7 * (1.05 - .5 * v) + .18 * tongues, 0, 1); write(name, np.clip(np.stack([c, c * (.62 + .35 * t), c * (.4 + .5 * t ** 2)], -1) * hue, 0, 1), c * 4, .9, a.astype(float), meters=1, **({'tintable': True} if tint else {}), alphaTest=.5, doubleSided=True, emissive=list(glow))
def lick(name, hue, glow, most, seed):
    """One soft tongue of fire: bright and dense inside, thin and dark at its edges, torn towards the tip."""
    n = lambda a, b, k: noise(np.stack([u.ravel() * a, v.ravel() * b, u.ravel() * 0 + seed], 1), k).reshape(N, N); x = u - .5 - .13 * np.sin(v * 6.3 + seed) * v ** 1.2 - .1 * n(1.5, 2.5, 3) * v; body = .34 * np.sin(np.clip(v + .015, 0, 1) ** .55 * math.pi) ** .9 + 1e-3
    t = np.clip(1 - np.abs(x) / body - (.55 * np.abs(n(9, 2.6, 5)) + .3 * np.abs(n(21, 6, 6))) * (.25 + v), 0, 1); a = most * smooth(t, 0., .55) * smooth(v, 0, .09) * (1 - .45 * smooth(v, .55, 1.)); c = .3 + .8 * smooth(t, .05, .9); write(name, np.clip(c[..., None] * np.array(hue), 0, 1), c * 2, .9, a, meters=1, alphaTest=.25, transparent=True, doubleSided=True, emissive=list(glow))
def fire():
    """Fire in three heats, one within the other: red outside, gold in the middle."""
    lick('Creatures_FireRed', (.9, .1, .01), (.2, .012, 0.), .62, 1); lick('Creatures_FireOrange', (1.2, .42, .04), (.34, .06, .003), .8, 2); lick('Creatures_FireGold', (1.3, .95, .3), (.6, .27, .03), .95, 3)
    feather('Creatures_FireFeather', {'emissive': [.11, .018, .001]})
def paper():
    rib = np.abs(np.sin(v * 12 * math.pi)); g = tile(6, 5, 2); fib = noise(np.stack([u.ravel() * 60, v.ravel() * 8, u.ravel() * 0], 1), 3, (60, 8, 9)).reshape(N, N); tear = (tile(4, 4, 15) > .47); stain = smooth(tile(3, 4, 19), .05, .4); c = np.clip(.86 + .1 * g + .04 * fib - .3 * (rib < .16) - .3 * stain, 0, 1); write('Creatures_Paper', np.repeat(c[..., None], 3, -1) * [1, .97, .9], -np.exp(-(rib / .16) ** 2) * -8 + g * 2, .85, (~tear).astype(float), meters=1, tintable=True, alphaTest=.5, doubleSided=True)
def mist():
    a = tile(4, 4, 31); b = tile(9, 9, 32); c = tile(23, 23, 33); h = a * .6 + b * .3 + c * .15; write('Creatures_Mist', np.repeat(np.clip(.86 + .16 * h, 0, 1)[..., None], 3, -1), h * 7, .97, None, meters=.9, tintable=True)
ALL = dict(mist=mist, fire=fire, flesh=flesh, fin=fin, wing=wing, leaves=leaves, rag=rag, feather=feather, flame=flame, paper=paper)
reset()
for k, f in ALL.items():
    if not ARGS or k in ARGS: f()
