"""A hoof for the soft shapes of BeastParts.py. Horses, ponies and mules are made by AnimalsHorses.py, centaurs by AnimalsCentaur.py."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from BeastParts import *

def hoof(b, bone, at, r=.055, tall=.085, tone=.16, lean=.35, mat='Horn', cloven=False, flat=False):
    """Stands at `at` (x, y); wider below, steeper behind."""
    V = []; F = []; n = 14; x, y = at; rows = [(0, 1.06), (.12, 1.05), (.55, .93), (.9, .84), (1., .74), (1.04, .5)]
    for h, w in rows:
        for j in range(n): a = j / n * math.tau; c, s = math.sin(a), math.cos(a); V.append((x + c * r * w * .93, y + s * r * w * (1.08 if s > 0 else .86) - h * tall * lean, max(0, h * tall * (1 - .18 * (s < 0) * -s * 1.0)) + .001))
    for i in range(len(rows) - 1):
        for j in range(n): a, c = i * n + j, i * n + (j + 1) % n; F += [(a, c + n, c), (a, a + n, c + n)]
    F += [(0, i, i + 1) for i in range(1, n - 1)]; t = tone if isinstance(tone, (tuple, list)) else (tone, tone * .86, tone * .72); C = [np.array(t) * (1.25 if 1 < i // n < 4 else .9) for i in range(len(V))]
    b.bit(V, F, mat, bone, C, uv=None if flat else [(j / n * .35, h * tall) for h, _ in rows for j in range(n)]) # flat: the horn is laid on by where the points are, which moves both ways on every face; around the hoof it smears at the seam and below
