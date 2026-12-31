"""Traps in a floor, for places::Place: bl.sh FloorTraps.py [FloorTrap TrapSpikes TrapWedges]
Three kinds that belong together, and version n of one fits version n of the others: FloorTrap is the plate with its holes, as somebody sees it who
knows what to look for; TrapSpikes comes up through these holes (its origin is the floor, its spikes stand .5 m over it: the game lowers it into
the ground); TrapWedges are the planks and wedges that somebody has jammed in it. People walk over all of them: nothing here to bump into."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kit import *

STEP = .30; N = 5
GRID = [((i - (N - 1) / 2) * STEP, (j - (N - 1) / 2) * STEP) for i in range(N) for j in range(N)]
def holes(v): return [p for k, p in enumerate(GRID) if v != 3 or (k % 2 == 0)]
def ring(x, y, r, mat, z): return lathe([(r, z - .004), (r, z + .006), (r * .72, z + .008), (r * .66, z + .001)], 10, (x, y, 0), mat=mat)
def pit(x, y, r, z): return lathe([(r, z), (0, z)], 10, (x, y, 0), mat='Coal')

def FloorTrap(v):
    """A plate that lies a little proud of the floor, with worn edges, holes with something dark in them, and old stains."""
    out = []; W = 1.72
    if v == 1: # one slab in an iron frame
        out += [board((W, W, .05), (0, 0, .004), mat='StoneCut', bevel=.012, wear=.004, cuts=3)]
        for a in range(4): out.append(board((W + .10, .07, .055), (0, 0, 0), mat='IronRust', bevel=.006, wear=.002)); place(out[-1], (0, 0, 0)); c = co(out[-1]); c[:, 1] -= W / 2 + .02; put(out[-1], c); place(out[-1], (0, 0, .006), (0, 0, 90 * a))
        for sx in (-1, 1):
            for sy in (-1, 1): out.append(nail((sx * (W / 2 + .02), sy * (W / 2 + .02), .032), r=.022))
    elif v == 2: # four plates of iron with a seam between them
        q = W / 2 - .012
        for sx in (-1, 1):
            for sy in (-1, 1):
                out.append(board((q, q, .045), (sx * (q / 2 + .012), sy * (q / 2 + .012), .006 + .004 * (sx * sy)), mat='Iron', bevel=.01, wear=.002, cuts=2))
                out += [nail((sx * a, sy * b, .03 + .004 * (sx * sy)), r=.017, mat='IronRust') for a, b in ((.07, .07), (q - .05, q - .05), (.07, q - .05), (q - .05, .07))]
    else: # tiles, some of them sunk
        k = 3; t = W / k
        for i in range(k):
            for j in range(k): d = (i + j) % 2; out.append(board((t - .014, t - .014, .05), ((i - 1) * t, (j - 1) * t, .006 - .010 * d), (rnd(-1, 1) * .5, rnd(-1, 1) * .5, 0), 'StoneDark' if d else 'StonePale', bevel=.010, wear=.005, cuts=2))
    top = .031
    for x, y in holes(v): out += [ring(x, y, .046, 'IronRust' if v != 2 else 'Brass', top + (.004 if v == 2 else 0)), pit(x, y, .036, top + .004)]
    # What it has done before
    for x, y, r in ((.18, -.12, .13), (-.33, .30, .09), (.42, .36, .07)):
        a = np.linspace(0, math.tau, 13, False); rr = [r * rnd(.62, 1.15) for _ in a]; s = new('stain', [(x, y, top + .0052)] + [(x + q * math.cos(b), y + q * math.sin(b), top + .0052) for b, q in zip(a, rr)], [(0, i + 1, (i + 1) % 13 + 1) for i in range(13)], 'IronRust'); out.append(grain_uv(s, 'x'))
    return out
def TrapSpikes(v):
    out = []
    for i, (x, y) in enumerate(holes(v)):
        h = .50 + rnd(-.05, .03); lean = (rnd(-3, 3), rnd(-3, 3), rnd(0, 360))
        if v == 1: o = lathe([(.026, -.12), (.026, .06), (.021, h * .55), (0, h)], 6, mat='Iron', angle=20)
        elif v == 2: o = lathe([(.018, -.12), (.018, h * .62), (.036, h * .66), (.024, h * .80), (0, h)], 6, mat='Steel', angle=20)
        else: o = lathe([(.030, -.12), (.030, .02), (.032, .05), (.017, h * .5), (0, h + .03)], 4, mat='Bronze', angle=10)
        out.append(place(o, (x, y, 0), lean))
        if i % 3 == 0: out.append(place(lathe([(.0165, h * .72), (.0095, h * .90), (.0, h + .004)], 6, mat='IronRust', angle=20), (x, y, .001), lean))
    return out
def TrapWedges(v):
    out = [board((1.62, .19, .035), (0, .30 * (1 if v == 1 else -1), .055), (0, 0, 7), 'WoodPale', bevel=.006), board((1.55, .17, .035), (.02, -.28 * (1 if v == 1 else -1), .058), (0, 0, -9), 'WoodOld', bevel=.006)]
    if v == 3: out.append(board((.18, 1.5, .035), (.34, 0, .095), (0, 0, 4), 'WoodOak', along='y', bevel=.006))
    for x, y, a in ((-.62, .02, 20), (.12, .02, -35), (.60, -.02, 70)): # driven into the seams
        w = new('wedge', [(-.10, -.035, 0), (.10, -.035, 0), (.10, .035, 0), (-.10, .035, 0), (.10, -.035, .085), (.10, .035, .085)], [(0, 3, 2, 1), (0, 1, 4), (3, 5, 2), (1, 2, 5, 4), (0, 4, 5, 3)], 'WoodOak'); out.append(place(grain_uv(w, 'x'), (x, y, .034), (0, 0, a)))
    out.append(tube(curve([(-.5, .30, .08), (-.2, .05, .06), (.1, -.1, .055), (.45, -.28, .085)], 5), .011, 6, 'Rope')); return out
for f in (FloorTrap, TrapSpikes, TrapWedges):
    if ARGS and f.__name__ not in ARGS: continue
    for v in (1, 2, 3): reset(40 + v); export(f'Works/{f.__name__}_{v}', [join(f(v), 'body')], ground=False, reach=.2, floor=.45)
