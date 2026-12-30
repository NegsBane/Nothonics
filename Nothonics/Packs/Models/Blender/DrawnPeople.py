"""Paints hair and the folds of cloth for drawn art styles (ArtStyle::Anime): bl.sh DrawnPeople.py [People_Hair Hair Cloth …], then node materials.cjs
Writes Materials/<name>/Tufts.png: red how light a lock or a fold is (0.5: the color as it is), green chance, the same all over a
lock, blue the line beside it. For People_Hair, whose locks are cut out of cards, alpha is their shape: few broad locks with a
point instead of single hairs, on the same cards (People_Hair.py, paint_hair). Faces: DrawnFaces.py. Fur: DrawnFur.py."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *

class Sheet:
    """A picture on which locks are laid over each other. around: what leaves it on one side comes in on the other."""
    def __init__(s, size, around, red=.5): s.S = size; s.around = around; s.R = np.full((size, size), red); s.G = np.full((size, size), .5); s.B = np.zeros((size, size)); s.A = np.zeros((size, size))
    def lock(s, X, Y, W, tone, chance, line=1.6, clip=None):
        """Along a line downwards: X in the middle and W half the width, for each of the rows Y."""
        x = np.arange(s.S) + .5
        for i, y in enumerate(Y):
            if not s.around and not 0 <= y < s.S or W[i] <= .05: continue
            y = int(y) % s.S; d = np.abs(x - X[i]); d = np.minimum(d, s.S - d) if s.around else d; c = np.clip(W[i] - d + .5, 0, 1); c = c * ((x > clip[0]) & (x < clip[1])) if clip else c; k = c > 0
            if not k.any(): continue
            other = np.abs(s.R[y, k] - tone) > .12; edge = np.clip(line + .5 - np.abs(W[i] - line * .5 - d[k]), 0, 1) * other if line else 0
            s.R[y, k] += (tone - s.R[y, k]) * c[k]; s.G[y, k] += (chance - s.G[y, k]) * c[k]; s.B[y, k] = s.B[y, k] * (1 - c[k]) + edge * c[k]; s.A[y, k] = np.maximum(s.A[y, k], c[k])
    def save(s, name, alpha=False, steps=25):
        p = np.ones((s.S, s.S, 4), np.float32); p[..., 0], p[..., 1], p[..., 2] = s.R, s.G, s.B; p[..., 3] = s.A if alpha else 1; p = np.round(np.clip(p, 0, 1) * steps) / steps; f = os.path.join(ASSETS, 'Materials', name, 'Tufts.png'); o = bpy.data.images.new('Tufts', s.S, s.S, alpha=alpha); o.alpha_mode = 'CHANNEL_PACKED'; o.colorspace_settings.name = 'Non-Color'; o.pixels.foreach_set(p[::-1].ravel()); o.filepath_raw = f; o.file_format = 'PNG'; o.save(); print(f'## {name}: {os.path.getsize(f) // 1024} KB')

def cards():
    """People_Hair: seven columns of locks, a brow, and lashes."""
    s = Sheet(1024, False); q = np.random.RandomState(5); w = 128
    for col in range(7):
        clip = (col * w + 1, (col + 1) * w - 1); y = np.arange(1024); t = y / 1023.
        # The locks have one tone; long dark and light ones, narrow at both ends, lie on them. Nothing begins with a flat end:
        # where cards cross each other that would look like tiles
        sets = [(4, 27., (0, 0), (.80, 1.), .50, .03), (3, 9., (.0, .16), (.80, 1.), .30, .03), (1, 6., (.04, .22), (.75, 1.), .70, .03)] if col < 4 else [(4, 17., (0, 0), (.72, 1.), .50, .03), (2, 8., (.05, .3), (.7, .95), .30, .03), (1, 6., (.1, .3), (.6, .9), .70, .03)] if col < 6 else [(3, 12., (0, 0), (.7, 1.), .46, .06)]
        for m, half, (b0, b1), (e0, e1), tone, vary in sets:
            for i in q.permutation(m):
                x0 = col * w + w * (i + .5) / m + q.uniform(-6, 6); begin, end = q.uniform(b0, b1), q.uniform(e0, e1); u = np.clip((t - begin) / (end - begin), 0, 1); bend = q.uniform(-10, 10)
                s.lock(x0 + bend * u ** 2 + 3.5 * np.sin(u * 5 + q.uniform(0, 6)), y, half * q.uniform(.85, 1.2) * np.where((t < end) & (t >= begin), (1 - u ** 2.2) ** .8, 0) * np.minimum(u / (.30 if b1 else .16), 1) ** .7, tone + q.uniform(-vary, vary), q.uniform(0, 1), 1.6, clip)
    y = np.arange(6, 504); t = (y - 6) / 498.; half = np.interp(t, [0, .05, .16, .42, .75, 1], [.18, .50, .72, .74, .40, .02]); s.lock(7 * w + 64 + 60 * (.10 - .10 * np.sin(t * 3.1)), y, 52 * half, .30, .5, 0, (7 * w + 2, 1022)) # the brow
    y = np.arange(514, 1022); x = (y - 514) / 508.; tips = np.max([np.clip(1 - np.abs(x - c) / .07, 0, 1) ** 1.3 * l for c, l in ((.10, .9), (.24, 1.), (.38, .85), (.53, .75), (.68, .6), (.84, .45))], axis=0); s.lock(np.full(len(y), 7 * w + 1.), y, 26 + 86 * tips, .3, .5, 0, (7 * w, 1023)) # lashes: the lid is on the left
    s.save('People_Hair', True)

def strands(name, size=1024, n=300, long=420., wide=12.):
    """Hair that covers all: caps below the locks, and braids."""
    s = Sheet(size, True, .45); q = np.random.RandomState(8)
    for i in range(n): L = int(long * q.uniform(.6, 1.3)); u = np.arange(L) / L; s.lock((q.uniform(0, size) + q.uniform(-9, 9) * np.sin(u * 3)) % size, q.uniform(0, size) + np.arange(L), wide * q.uniform(.7, 1.4) * np.minimum((u / .25) ** .5, 1) * np.clip((1 - u) / .75, 0, 1) ** .8, float(q.choice([.29, .5, .5, .5, .71]) + q.uniform(-.03, .03)), q.uniform(0, 1), 1.4)
    s.save(name)

def folds(name, size=512, n=13, seed=3, deep=1.):
    """Cloth that hangs: a few long folds, narrow at both ends, with light beside some of them. Only as many as an artist draws."""
    s = Sheet(size, True); q = np.random.RandomState(seed); taken = []
    for i in range(n):
        for _ in range(60): # not close to others
            x, y = q.uniform(0, size, 2); L = q.uniform(150, 330)
            if all(min(abs(x - a), size - abs(x - a)) > 26 or min((y - b) % size, (b - y) % size) > 230 for a, b in taken): break
        taken.append((x, y)); u = np.arange(int(L)) / L; X = x + q.uniform(-16, 16) * u ** 2 + 5 * np.sin(u * 4 + q.uniform(0, 6)); W = q.uniform(4.5, 9.5) * deep * np.sin(np.pi * u ** q.uniform(.6, 1.5)) ** 1.2; Y = y + np.arange(int(L)); side = q.choice([-1, 1]); s.lock((X + side * W * 1.5) % size, Y + 14, W * .5, .72, .8, 0) if i % 2 else None; s.lock(X % size, Y, W, .22, .15, 0)
    s.save(name, steps=50)

DO = {'People_Hair': cards, 'Hair': lambda: strands('Hair'), 'FurBrown': lambda: strands('FurBrown', n=620, long=190., wide=15.), 'Cloth': lambda: folds('Cloth'), 'Wool': lambda: folds('Wool', n=11, seed=5, deep=1.2), 'Linen': lambda: folds('Linen', n=15, seed=9, deep=.9), 'Velvet': lambda: folds('Velvet', n=12, seed=12, deep=1.25)}
if __name__ == '__main__':
    reset()
    for a in ARGS or DO: DO[a]()
