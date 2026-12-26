"""Spirits that float (wisps, haunted bells, fire, water, storm) and things that woke up at night (umbrella, lantern, flying head, monk of the sea, a strip of cloth).
Names as arguments make only those: bl.sh Creatures_spirits.py Flame_1"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Creatures_flesh import *
Body.counter = .1
from Creatures_grown import skull

O = A(0, 0, .55)
def o(a, y=0.): return A(math.sin(a), math.cos(a), y)
def tongues(H, B, places, length, width, skin, C=1., n=4, lean=.0, q=None, up=1.):
    """Flames: two crossed pictures at each place."""
    q = q or np.random.RandomState(1)
    for p, d in places:
        L = length * q.uniform(.7, 1.3); w = unit(np.asarray(d) * lean + A(q.normal(0, .12), q.normal(0, .12), up)); u = unit(np.cross(w, q.normal(size=3)))
        if isinstance(C, str):  # a large one and two thin ones beside it
            c_, s_ = q.uniform(-.4, .4), q.uniform(-.5, .5); hot = .5 if C == 'red' else 1.1; wd = width * L / length * .74; [B.blaze(p, w, e, L * 1.12, wd, skin, c_, s_, hot) for e in (u, np.cross(w, u))]
            for k in (-1, 1): B.blaze(p + u * k * width * .3 + w * L * .1, w + u * k * .16 + q.normal(0, .08, 3), np.cross(w, u) if k > 0 else u, L * q.uniform(.6, .95), wd * .62, skin, -c_, s_ * k, hot)
            continue
        for f in (0, 1): H.card(p, w, u if f == 0 else np.cross(w, u), L, width * L / length, n, skin, C=C * np.repeat(np.linspace(1., .85, n + 1), 2), curl=q.uniform(-.4, .4), side=q.uniform(-.5, .5))
def face(B, c, s, skin, mat_='Glow@eyes', mouth='Coal', grin=1., k=.0):
    """Holes for eyes and mouth, as dark or shining shapes on the front of something."""
    E = B.heap(mat_)
    for m in (-1, 1): E.put([c + A(m * x, y, z) * s for x, y, z in ((.035, .02, .01), (.09, .008, -.028), (.15, -.03, .02), (.13, -.02, .055), (.05, .015, .06))], [(0, 1, 2, 3, 4) if m < 0 else (4, 3, 2, 1, 0)], np.zeros((5, 2)), 1., skin)

def flame(n):
    B = Body('f_flame', .007, 210 + n); J = B.J; arms = [[1 + 3 * i + k for k in range(3)] for i in range(5)]; q = np.random.RandomState(n); F1, F2 = B.heap('Creatures_Flame@coat'), B.heap('Creatures_Flame@light'); g = lambda x, y, z: O + A(x, y, z); E = B.heap('Glow@light')
    if n == 1:  # a skull of glowing coals within the fire
        B.egg(g(0, 0, .02), (.165, .175, .165), k=.03).egg(g(0, .09, -.09), (.1, .1, .1), k=.05).tube([g(-.1, .13, .07), g(0, .175, .045), g(.1, .13, .07)], [.03, .035, .03], k=.02, steps=3); [B.egg(g(s * .068, .165, .01), (.045, .06, .036), (0, s * 20, 0), k=.015, op='cut') for s in (-1, 1)]; B.egg(g(0, .185, -.055), (.02, .04, .028), k=.01, op='cut').egg(g(0, .16, -.135), (.075, .08, .032), k=.01, op='cut'); [B.tube([g(s * .1, .02, .14), g(s * .19, .0, .22), g(s * .17, .02, .34)], [.045, .032, .008], k=.03, steps=4) for s in (-1, 1)]
        T = B.heap('RockDark'); [T.spike([g(x, .185 - x * x * 6, z), g(x, .195 - x * x * 6, z + .045 * u)], .012, 4, 0, C=[.6, 1], steps=1) for i in range(6) for x in [-.055 + .022 * i] for z, u in ((-.112, -1), (-.165, 1))]
    if n == 2: B.tube([g(0, 0, -.18), g(.05, .02, -.05), g(-.03, .03, .1), g(.03, -.0, .25)], [.03, .1, .09, .03], k=.03, steps=5).egg(g(0, .05, .06), (.11, .1, .12), k=.04); [B.egg(g(s * .045, .14, .08), (.03, .04, .022), (0, s * 25, 0), k=.01, op='cut') for s in (-1, 1)]; B.egg(g(0, .14, .0), (.04, .05, .022), k=.01, op='cut')
    if n == 3:
        for i in range(12): a = i * 2.4; z = -.14 + .025 * i; r = .17 * math.sin(math.pi * (.2 + .6 * i / 11)); rk = rock((.13, .12, .12), 50 + i, 110, 'RockDark'); place(rk, g(math.sin(a) * r, math.cos(a) * r, z), (i * 40, i * 70, 0)); B.part(rk, 0, .8)
        B.egg(g(0, 0, .0), (.15, .15, .17), k=.02); f = np.linspace(0, math.tau, 13)
        for j, l in enumerate(arms): [B.part(place(rock((.07, .06, .09), 70 + j + 9 * k, 60, 'RockDark'), J[l[k]] + o(j * 1.257) * (.1 - .03 * k), (j * 50, k * 80, 0)), l[k], .8) for k in range(3)]
        [E.eye(g(s * .06, .155, .04), .035, (s * .3, 1, 0), 0, pupil=.01) for s in (-1, 1)]
    crack = lambda c, m: .075 - cells(c * 13, 3)[1] + .05 * noise(c * 9, 4) - (.05 if n != 3 else -1)
    B.carve(3000, 'RockDark', lambda c, m: c + m * (.02 * smooth(cells(c * 13, 3)[1], 0, .25) - .012 + .006 * fbm(c * 22, 3, 3))[:, None], .7 if False else None, split=[('Ember', crack)], cavity=.5)
    if n != 3: [E.eye(g(s * (.068 if n == 1 else .045), .13 if n == 1 else .12, .012 if n == 1 else .08), .03 if n == 1 else .022, (s * .2, 1, .0), 0, pupil=.01) for s in (-1, 1)]
    ring = lambda k, r, z, off=0.: [(g(math.sin(a) * r, math.cos(a) * r, z), o(a)) for a in np.arange(k) * math.tau / k + off]
    back = lambda L: [p for p in L if p[0][1] < .1]
    tongues(F1, B, back(ring(11, .15, -.16)), .5, .2, 0, 'red', q=q, lean=.25); tongues(F2, B, back(ring(7, .1, -.02, .3)), .42, .17, 0, 'gold', q=q, lean=.1); tongues(F1, B, [(p, d * -.6) for p, d in ring(9, .07, -.2)], .2, .13, 0, 'red', q=q, up=-1., lean=.3); tongues(F2, B, [(g(s * .13, .05, .1), A(s, 0, 0)) for s in (-1, 1)], .3, .1, 0, 'gold', q=q, lean=.3)
    for j, l in enumerate(arms):
        for k in range(3): tongues(F1 if k < 2 else F2, B, [(J[l[k]] - (0, 0, .05), o(j * 1.257))], .34 - .05 * k, .16 - .025 * k, l[k], 'red' if k < 2 else 'gold', q=q, lean=.12)
    S = B.heap('Ember')  # sparks
    for i in range(26): p = g(*(o(q.uniform(0, 6.3)) * q.uniform(.1, .34))[:2], q.uniform(-.1, .75)); r = q.uniform(.004, .01); S.loft([p, p + (0, 0, r), p + (0, 0, r * 3)], [r * .6, r, r * .1], 4, int(arms[i % 5][min(2, i % 3)]), caps=(True, False))
    B.finish('Creatures/Flame_%d' % n, ground=False, reach=.15, floor=.5)

def wave(n):
    B = Body('f_wave', .0085, 220 + n); J = B.J; arms = [[1 + 3 * i + k for k in range(3)] for i in range(5)]; q = np.random.RandomState(n); W = 'Water' if False else 'Slime@coat'; E = B.heap('Glow@eyes'); F = B.heap('Creatures_Rag@light')
    if n == 1:  # a breaker that leans over
        B.egg((0, -.02, .16), (.44, .4, .2), k=.06).tube([(0, -.12, .2), (0, -.16, .5), (0, -.08, .8), (0, .1, .98), (0, .3, .96), (0, .38, .84)], [.32, .27, .21, .15, .09, .035], k=.08, steps=5, flat=((1, 0, 0), 1.35)); [B.tube([(s * .22, -.05, .3), (s * .34, .1, .52), (s * .33, .3, .56), (s * .26, .42, .42)], [.13, .09, .065, .03], k=.07, steps=4) for s in (-1, 1)]; hd = A(0, .1, .62); lip = [A(x, .33 - .25 * x * x * 4, .93 - x * x * .8) for x in np.linspace(-.27, .27, 9)]
    if n == 2:  # a waterspout
        B.tube([(0, 0, .02), (.05, 0, .2), (-.04, .02, .42), (.03, .0, .66), (0, .0, .9), (0, 0, 1.08)], [.4, .19, .15, .19, .26, .34], k=.06, steps=6).egg((0, 0, 1.12), (.25, .25, .1), k=.05, op='cut').egg((0, .1, .74), (.15, .14, .15), k=.06); [B.tube([A(math.sin(a + t * 5) * (.2 + .13 * t * t), math.cos(a + t * 5) * (.2 + .13 * t * t), .06 + .98 * t) for t in np.linspace(0, 1, 9)], [.07] + [.05] * 7 + [.02], k=.04, steps=3) for a in (0, 2.1, 4.2)]; hd = A(0, .12, .74); lip = [o(a) * .35 + A(0, 0, 1.08) for a in np.linspace(0, math.tau, 13)]
    if n == 3:  # one that rises with arms
        B.egg((0, -.02, .12), (.46, .44, .15), k=.06).tube([(0, 0, .1), (0, -.04, .4), (0, 0, .68), (0, .06, .9)], [.33, .21, .23, .13], k=.08, steps=5, flat=((1, 0, 0), 1.2)).egg((0, .08, .93), (.12, .13, .14), k=.05); [B.tube([(s * .18, .0, .72), (s * .4, .04, .72), (s * .47, .22, .6), (s * .42, .4, .68)], [.12, .085, .08, .1], k=.06, steps=4) for s in (-1, 1)]; [B.tube([A(s * .42, .4, .68), A(s * (.36 + .06 * i), .5, .7 - .04 * abs(i - 1)), A(s * (.34 + .07 * i), .56, .6 - .04 * abs(i - 1))], [.05, .035, .008], k=.03, steps=3) for s in (-1, 1) for i in range(3)]; hd = A(0, .14, .94); lip = [A(x, .0 - .3 * abs(x), 1.05 - abs(x) * .7) for x in np.linspace(-.2, .2, 9)]
    for s in (-1, 1): B.egg(hd + A(s * .075, .1, .03), (.05, .075, .03), (0, s * 22, 0), k=.02, op='cut').tube([hd + A(s * .13, .06, .1), hd + A(s * .07, .13, .075), hd + A(s * .02, .13, .04)], [.02, .03, .02], k=.03, steps=3)
    B.egg(hd + A(0, .12, -.1), (.085, .09, .045), k=.02, op='cut')
    for i in range(12): a = i * .5236 + .2; r = q.uniform(.38, .5); B.tube([o(a) * (r - .12) + A(0, 0, .1), o(a) * r + A(0, 0, .15), o(a) * (r + .07) + A(0, 0, .06)], [.07, .05, .015], k=.05, steps=2)
    flow = lambda c: np.stack([np.arctan2(c[:, 0], c[:, 1]) * 2.2 + c[:, 2] * (4. if n == 2 else 1.2), c[:, 2] * 1.3, np.hypot(c[:, 0], c[:, 1]) * 3], 1)
    B.carve(6500, W, lambda c, m: c + m * (.02 * np.abs(noise(flow(c) * 2.4, 3)) + .009 * noise(flow(c) * [6, 3, 3], 5) + .004 * noise(c * 30, 2))[:, None], lambda c, m: (.5 + .5 * smooth(c[:, 2] + .15 * noise(c * 5, 3), .05, .95)) * (1 + .2 * m[:, 2]), split=[('Slime@light', lambda c, m: fbm(flow(c) * [3, 2.2, 1], 3, 7) - .16 - .25 * smooth(1.1 - c[:, 2], 0, 1.1) + .2 * smooth(.14 - c[:, 2], 0, .1))], cavity=.6)
    [E.eye(hd + A(s * .075, .072, .03), .032, (s * .25, 1, 0), 0, pupil=.2) for s in (-1, 1)]
    Sp = B.heap('Slime@light')  # foam and drops
    for i in range(len(lip) - 1):
        for k in range(2): a, b = lip[i], lip[i + 1]; p = mix(a, b, q.rand()); d = unit(A(q.normal(0, .5), 1 if n != 2 else 0, q.uniform(-.8, .3)) + (o(math.atan2(p[0], p[1])) if n == 2 else 0)); F.card(p - d * .05, d, A(0, .3, 1), q.uniform(.1, .2), q.uniform(.08, .13), 2, 0, C=1.1, curl=1.2)
    for i in range(46): p = lip[i % len(lip)] + A(q.normal(0, .09), q.normal(.04, .09), q.normal(0, .1)); r = q.uniform(.005, .016); Sp.loft([p - (0, 0, r), p, p + (0, 0, r * 1.3)], [r * .5, r, r * .2], 5, 0, C=1.1)
    for i in range(22): a = i * .2856; F.card(o(a) * .4 + A(0, 0, .03), unit(o(a) + (0, 0, .25)), (0, 0, 1), .17, .17, 1, 0, C=1.)
    if n == 1: [B.part(place(rock((.09, .07, .06), i, 50, 'RockGranite'), o(i * 2.) * .3 + A(0, 0, .27), (i * 50, 0, 0)), 0, .8) for i in range(4)]
    for j, l in enumerate(arms):  # water that runs down
        for k in range(2): a = j * 1.257 + k * .5; p = J[l[0]] * [1.7, 1.7, 1]; L = [o(a) * (.27 + .02 * k) + A(0, 0, .45), o(a) * .33 + A(0, 0, .3), o(a) * .4 + A(0, 0, .12), o(a) * .47 + A(0, 0, .03)]; Sp.loft(bend(L, 3), np.linspace(.014, .03, 10), 6, {'chain': l, 'soft': 1.}, C=.95)
    B.finish('Creatures/Wave_%d' % n, reach=.3, floor=.45)

def cloud(n):
    B = Body('f_cloud', .0095, 230 + n); J = B.J; arms = [[1 + 3 * i + k for k in range(3)] for i in range(5)]; q = np.random.RandomState(n + 3); W = 'Creatures_Mist@coat'; E = B.heap('Glow@eyes'); G = B.heap('Glow@light'); g = lambda x, y, z: O + A(x, y, z); R = B.heap('Creatures_Rag@coat')
    if n == 1:
        B.egg(g(0, 0, .02), (.34, .24, .17), k=.05); [B.egg(g(math.sin(i * 2.4) * .33 * (i / 26) ** .4, math.cos(i * 2.4) * .22 * (i / 26) ** .4, .04 + .17 * q.uniform(-.6, 1) * (1 - .5 * i / 26)), q.uniform(.07, .135), k=.025) for i in range(26)]; fc = g(0, .22, .04); [B.tube([g(s * .3, .0, -.02), g(s * .46, .1, .02), g(s * .5, .26, -.03)], [.1, .085, .05], k=.05, steps=4) for s in (-1, 1)]
    if n == 2:
        B.tube([g(0, 0, -.42), g(.05, .02, -.25), g(-.03, .0, -.05), g(.02, 0, .18), g(0, 0, .4)], [.025, .07, .13, .2, .3], k=.05, steps=6); [B.tube([A(*(o(a + t * 7) * (.05 + .28 * t ** 1.2))[:2], .13 + .84 * t) for t in np.linspace(0, 1, 12)], np.linspace(.02, .06, 12), k=.02, steps=3) for a in (0, 1.57, 3.14, 4.71)]; [B.egg(g(*(o(i * 2.4) * .26)[:2], .4 + .05 * math.sin(i)), q.uniform(.07, .12), k=.03) for i in range(12)]; fc = g(0, .185, .16)
    if n == 3:
        B.egg(g(0, .02, .22), (.14, .14, .16), k=.05).egg(g(0, -.02, .02), (.21, .15, .15), k=.06).tube([g(0, 0, -.05), g(.04, .0, -.2), g(-.05, .03, -.33), g(.03, .0, -.46)], [.15, .1, .06, .015], k=.05, steps=5); [B.tube([g(s * .17, .0, .08), g(s * .33, .06, .02), g(s * .36, .24, .04)], [.09, .07, .06], k=.04, steps=4).egg(g(s * .35, .3, .05), (.07, .07, .06), k=.03) for s in (-1, 1)]; [B.egg(g(*(o(2.2 + i * .48) * .14)[:2], .3 + .06 * math.cos(i)), q.uniform(.05, .09), k=.02) for i in range(9)]; [B.egg(g(math.sin(i * 2.4) * .2, math.cos(i * 2.4) * .1 - .05, .05 + .1 * math.cos(i)), q.uniform(.06, .09), k=.02) for i in range(10)]; fc = g(0, .135, .23)
    for s in (-1, 1): B.egg(fc + A(s * .075, .04, .02), (.048, .07, .03), (0, s * 25, 0), k=.02, op='cut').tube([fc + A(s * .14, -.02, .085), fc + A(s * .075, .035, .07), fc + A(s * .02, .04, .035)], [.022, .034, .022], k=.03, steps=3)
    B.egg(fc + A(0, .04, -.085), (.07, .07, .036), k=.02, op='cut')
    tw = lambda c: np.stack([np.arctan2(c[:, 0], c[:, 1]) * 2, c[:, 2] * 9 - np.arctan2(c[:, 0], c[:, 1]) * (1.6 if n == 2 else 0), c[:, 2] * 0], 1)
    B.carve(6500, W, lambda c, m: c + m * ((.022 if n != 2 else .008) * np.abs(noise(c * 9, 3)) + .01 * np.abs(noise(c * 19, 4)) + (.014 * np.sin(tw(c)[:, 1] * 3) if n == 2 else 0))[:, None], lambda c, m: (.42 + .58 * smooth(m[:, 2] + .25 * noise(c * 6, 3), -.7, .7)), cavity=.5)
    [E.eye(fc + A(s * .075, .012, .02), .03, (s * .25, 1, 0), 0, pupil=.18) for s in (-1, 1)]
    def bolt(p, d, L, r, sk, m=5):
        P = [p]; 
        for i in range(m): P.append(P[-1] + d * L / m + q.normal(0, L * .09, 3))
        G.loft(P, np.linspace(r, r * .15, len(P)), 4, sk); k = P[2]; G.loft([k, k + (d + q.normal(0, .5, 3)) * L * .2, k + (d + q.normal(0, .5, 3)) * L * .33], [r * .6, r * .4, r * .1], 4, sk)
    for j, l in enumerate(arms):
        if n != 3: bolt(J[l[0]] * [1.2, 1.2, 1] - (0, 0, .06 if n == 1 else .1), unit(o(j * 1.257) * .3 - A(0, 0, 1)), .3 if n == 1 else .2, .009, l[1])
        for k in range(4): a = j * 1.257 + k * .3; R.card(J[l[0]] * [1.3, 1.3, 1] + o(a) * .06 - A(0, 0, .02 + .02 * k), unit(o(a) * .35 + A(q.normal(0, .3), q.normal(0, .3), -1)), o(a), q.uniform(.18, .36), .12, 3, {'chain': l, 'soft': 1.}, C=np.repeat(np.linspace(.6, .95, 4), 2), curl=q.uniform(-.8, .8))
    if n == 2:
        Lv = B.heap('Moss')
        for i in range(30): a = i * 2.4; z = q.uniform(-.4, .4); r = .13 + .3 * (z + .42) + q.uniform(0, .08); t = A(math.cos(a), -math.sin(a), .25); Lv.leaf(g(*(o(a) * r)[:2], z), t + A(0, 0, q.uniform(-.6, .6)), o(a) + A(0, 0, q.uniform(-1, 1)), .085, .034, 2, 0, C=.9, both=True)
        for i in range(8): a0 = i * .8; z = -.3 + .09 * i; r = .12 + .3 * (z + .42); P = [g(*(o(a0 + t * .5) * r)[:2], z + t * .05) for t in range(5)]; V = []; U = []; [(V.append(p - (0, 0, .03)), V.append(p + (0, 0, .03)), U.append((0, .1 + .15 * k)), U.append((1, .1 + .15 * k))) for k, p in enumerate(P)]; R.put(V, [(2 * k, 2 * k + 1, 2 * k + 3, 2 * k + 2) for k in range(4)], U, 1.1, 0)
    B.finish('Creatures/Cloud_%d' % n, ground=False, reach=.25, floor=.4)

def bell(n):
    B = Body('f_bell', .008, 240 + n); J = B.J; arms = [[1 + 3 * i + k for k in range(3)] for i in range(5)]; q = np.random.RandomState(n); Br = 'Bronze@coat' if False else 'Bronze'; H = B.heap('Bronze'); g = lambda x, y, z: O + A(x, y, z); G = B.heap('Glow@eyes'); L = B.heap('Glow@light')
    pr = {1: [(.33, -.2), (.335, -.17), (.31, -.14), (.27, -.05), (.24, .06), (.225, .17), (.21, .25), (.17, .3), (.09, .33), (.03, .335)], 2: [(.3, -.22), (.32, -.19), (.31, -.12), (.285, .0), (.275, .12), (.265, .22), (.24, .28), (.16, .33), (.06, .345), (.02, .35)], 3: [(.37, -.2), (.36, -.165), (.3, -.13), (.235, -.05), (.2, .05), (.19, .15), (.2, .2), (.17, .26), (.09, .3), (.03, .305)]}[n]
    inner = [(r - .035, z + .015) for r, z in pr[:-2]][::-1]; full = [(0.004, .27)] + inner + pr; m = 36; V = []; F = []; U = []; C = []; dent = lambda a, z: 1 - .05 * math.exp(-((a - 1.1) / .25) ** 2 - ((z + .02) / .08) ** 2); crack = (lambda a, z: (n != 1) and abs(a - 5.55 - .1 * math.sin(z * 40)) < .055 * (1 - (z + .22) / .34) and z < .12)
    for i, (r, z) in enumerate(full):
        for j in range(m): a = j / m * math.tau; w = dent(a, z); chip = .02 * (n == 3) * (i == len(inner) + 1) * (noise(np.array([[a * 3, 0, 0]]), 3)[0]); V.append(g(*(o(a) * r * w)[:2], z + chip)); U.append((a * .3, i * .05)); C.append((.95 + .12 * noise(np.array([[a * 2, z * 9, 0]]), 5)[0]) * (.35 if i <= len(inner) else 1.))
    for i in range(len(full) - 1):
        for j in range(m):
            a = (j + .5) / m * math.tau; z = (full[i][1] + full[i + 1][1]) / 2
            if crack(a, z): continue
            F.append((i * m + j, (i + 1) * m + j, (i + 1) * m + (j + 1) % m, i * m + (j + 1) % m))
    H.put(V, [f[::-1] for f in F], U, C, 0); rad = lambda z: np.interp(z, [p[1] for p in pr], [p[0] for p in pr])
    for z, r in ((-.135, .011), (-.115, .007), (.2, .01), (.225, .007), (.02, .006)):  # raised bands
        P = [g(*(o(a) * (rad(z) + .002) * dent(a, z))[:2], z) for a in np.linspace(0, math.tau, m + 1) if not crack(a, z)]; H.loft(P, r, 5, 0, C=1.05)
    for i in range(12): a = i * math.tau / 12; z = .11; (not crack(a, z)) and H.spike([g(*(o(a) * rad(z))[:2], z), g(*(o(a) * (rad(z) + .03))[:2], z)], .017, 6, 0, C=1.1, steps=1, power=.5, tip=.5) if n == 2 else None
    fz = .02 if n != 3 else .03; fr = rad(fz)  # a face that presses through the metal
    B.egg(g(0, fr - .055, fz), (.12, .07, .15), k=.03); [B.egg(g(s * .048, fr + .01, fz + .03), (.03, .04, .024), (0, s * 14, 0), k=.02, op='cut').tube([g(s * .095, fr - .03, fz + .07), g(s * .05, fr + .012, fz + .068), g(s * .015, fr + .015, fz + .045)], [.012, .018, .014], k=.02, steps=2) for s in (-1, 1)]; B.tube([g(0, fr + .01, fz + .05), g(0, fr + .032, fz - .01)], [.012, .02], k=.02).egg(g(0, fr + .015, fz - .075), (.04 if n != 2 else .055, .05, .045 if n != 2 else .022), k=.015, op='cut'); B.carve(1500, 'Bronze', lambda c, m_: c + m_ * .003 * fbm(c * 20, 3, 2)[:, None], lambda c, m_: .95, cavity=.7); [G.eye(g(s * .048, fr - .012, fz + .028), .024, (s * .2, 1, 0), 0, pupil=.15) for s in (-1, 1)]; G.loft([g(0, fr - .03, fz - .075 - .03), g(0, fr - .025, fz - .075), g(0, fr - .03, fz - .045)], [.015, .035, .012], 6, 0, C=.8)
    W = B.heap('WoodOld'); I = B.heap('Iron'); top = pr[-1][1]; H.loft([g(-.045, 0, top - .01), g(-.05, 0, top + .06), g(0, 0, top + .095), g(.05, 0, top + .06), g(.045, 0, top - .01)], .018, 7, 0)
    if n != 2: bm = board((.5 if n == 1 else .62, .085, .09), g(0, 0, top + .13), (0, 4, 0), 'WoodOld'); B.part(bm, 0, .9); [I.loft([g(s * .05, .05, top + .04), g(s * .05, .052, top + .18), g(s * .05, -.052, top + .18), g(s * .05, -.05, top + .04)], .009, 5, 0) for s in (-1, 1)]
    if n == 3: [I.loft([g(.29 - .0 * i, 0, top + .1 - .035 * i) + A(.012 * (i % 2), .012 * ((i + 1) % 2), 0) + .02 * o(a) * [1, 1, 0] + A(0, 0, .022 * math.sin(a)) for a in np.linspace(0, math.tau, 7)], .006, 4, 0) for i in range(7)]
    if n == 2:  # chains it has torn off
        for s in (-1, 1):
            for i in range(9): c = g(s * (.05 + .035 * i), -.0 - .01 * i, top + .08 - .012 * i * i * .5); e1, e2 = (A(0, 1, 0), A(0, 0, 1)) if i % 2 else (A(1, 0, 0) * .9, A(0, 1, 0)); I.loft([c + (e1 * math.cos(a) * .018 + unit(A(s, 0, -.2 - .1 * i)) * math.sin(a) * .028) for a in np.linspace(0, math.tau, 8)], .0065, 4, 0)
    I.loft([g(0, 0, .2), g(.02, .0, -.1), g(.035, .01, -.24)], [.014, .016, .02], 6, 0); f = np.linspace(0, math.pi, 6); I.loft([g(.04, .01, -.27 - .05 * math.cos(x)) for x in f], .05 * np.sin(f) + .002, 9, 0)
    R = B.heap('Creatures_Rag@light')
    for j, l in enumerate(arms):  # shrouds that hang below, and grasping hands of mist
        for k in range(5): a = j * 1.257 + (k - 2) * .25; r = q.uniform(.17, .27); R.card(o(a) * r + A(0, 0, .42), unit(o(a) * q.uniform(-.1, .25) - A(0, 0, 1)), o(a), q.uniform(.32, .52), .17, 4, {'chain': l, 'soft': 1.}, C=np.repeat(np.linspace(.45, 1., 5), 2), curl=q.uniform(-.5, .5))
        if n != 2 and j in (0, 1, 4) or n == 2: P = bend([J[l[0]], J[l[1]] + o(j * 1.257) * .06, J[l[2]] + o(j * 1.257) * .12 + (0, 0, .06)], 3); L.loft(P, np.linspace(.02, .013, 7), 6, {'chain': l, 'soft': 1.}, C=.6); [L.loft(bend([P[-1], P[-1] + unit(o(j * 1.257 + (i - 1.5) * .4) - (0, 0, .4)) * .06, P[-1] + unit(o(j * 1.257 + (i - 1.5) * .4) - (0, 0, 1.4)) * .11], 2), [.009, .008, .007, .005, .002], 4, l[2], C=.7) for i in range(4)]
    B.finish('Creatures/BellSpirit_%d' % n, ground=False, reach=.25, floor=.4)

def wisp(n):
    B = Body('f_wisp', .006, 250 + n); J = B.J; arms = [[1 + 3 * i + k for k in range(3)] for i in range(5)]; q = np.random.RandomState(n); g = lambda x, y, z: O + A(x, y, z); E = B.heap('Coal'); F = B.heap('Creatures_Flame@coat'); G = B.heap('Glow@coat')
    if n == 1:  # a small face of light with a tail of fire
        B.egg(g(0, 0, 0), (.15, .15, .15), k=.03).tube([g(0, 0, .1), g(.01, -.04, .2), g(-.02, -.08, .32), g(.03, -.1, .42)], [.1, .07, .035, .006], k=.05, steps=5); hd = g(0, .13, .0)
    if n == 2: skull(B, g(0, -.02, .02), .33, (0, 1, 0), 0, C=1.); hd = None; f = np.linspace(0, math.pi, 7); G.loft([g(0, -.01, .055 + .1 * math.cos(x) * -1) for x in f], .1 * np.sin(f) + .002, 10, 0); [G.eye(g(s * .05, .118, .02), .036, (s * .1, 1, 0), 0, pupil=.01) for s in (-1, 1)]
    if n == 3:  # a stone in rings of light
        for i in range(7): rk = rock((.1, .09, .15), 30 + i, 90, 'CrystalClear@coat'); a = i * 2.4; place(rk, g(*(o(a) * (.075 if i else 0))[:2], -.09 + .02 * i), (math.cos(a) * 30, math.sin(a) * 30, i * 50)); B.part(rk, 0, 1.)
        f = np.linspace(0, math.pi, 8); G.loft([g(0, 0, -.085 * math.cos(x)) for x in f], .085 * np.sin(f) + .002, 10, 0); hd = g(0, .1, .0)
        for k, (r, ti) in enumerate(((.23, 25), (.28, -38), (.2, 80))): M = turned(ti, 20 * k, 40 * k); m = 28; P = [O + M @ (o(a) * r) for a in np.linspace(.3 * k, 5.6 + .3 * k, m)]; G.loft(P, .009 * np.sin(np.linspace(.15, math.pi - .05, m)) + .001, 4, 0)
    if n != 2:
        for s in (-1, 1): d = unit(A(s * .42, 1, .12)); E.eye(g(*(d * (.132 if n == 1 else .145))), .034, d, 0, pupil=1.3, slit=1.)
        E.put([g(*(unit(A(math.sin(a) * .22, 1, -.3 + .1 * math.cos(a) * (1.4 if math.cos(a) < 0 else .4)))) * (.153 if n == 1 else .15)) for a in np.linspace(0, math.tau, 9)[:-1]], [tuple(range(8))], np.zeros((8, 2)), .2, 0)
    if n == 1: B.carve(1500, 'Glow@coat', lambda c, m: c + m * (.008 * noise(c * 8, 3))[:, None], None)
    ring = [(g(*(o(a) * .1)[:2], -.04), o(a)) for a in np.arange(9) * .698 + .35]; tongues(F, B, [r for r in ring if r[0][1] < .06], .38, .2, 0, 1., q=q, lean=.25)
    tongues(F, B, [(g(*(o(a) * .07)[:2], -.08), o(a)) for a in np.arange(6) * 1.05], .22, .13, 0, .9, q=q, up=-1, lean=.4)
    for j, l in enumerate(arms):
        d = o(j * 1.257)
        for k in range(3): tongues(F, B, [(J[l[k]] + (0, 0, .06), d)], .2 - .035 * k, .1 - .02 * k, l[k], .9, q=q, up=-1, lean=.15, n=2)
    for i in range(22): p = O + unit(q.normal(size=3)) * q.uniform(.22, .38); r = q.uniform(.004, .009); G.loft([p - (0, 0, r), p, p + (0, 0, r)], [r * .3, r, r * .3], 4, int(arms[i % 5][1]))
    B.finish('Creatures/Wisp_%d' % n, ground=False, reach=.1, floor=.7)

# ---------------------------------------------------------------- things that woke up
TAILS = [[1 + 4 * i + k for k in range(4)] for i in range(7)]; ARMS = [[29, 30, 31], [32, 33, 34]]
def tongue(B, P, r, skin, C=1.): L = bend(P, 5); B.heap('Creatures_Flesh').loft(L, r * np.interp(np.linspace(0, 1, len(L)), [0, .3, .8, 1], [.8, 1, .75, .1]), 8, skin, C=C * np.linspace(.6, 1.1, len(L)), wide=1.9)
def hand(B, l, s, r, mat_, C=1., long=1.):
    """A thin arm with a hand of four fingers over a chain of three bones."""
    P = B.J[l]; H = B.heap(mat_); k = {'chain': [0] + l, 'soft': .6}; L = bend([P[0] - unit(P[1] - P[0]) * .03, P[0], P[1] + (0, 0, -.02), P[2]], 4); H.loft(L, r * np.interp(np.linspace(0, 1, 13), [0, .3, .6, .85, 1], [1.1, .85, 1., .65, .8]), 7, k, C=C); d = unit(P[2] - P[1]); v = unit(np.cross(d, (0, 0, 1))); u = np.cross(v, d); H.loft([P[2] - d * .01, P[2] + d * .03, P[2] + d * .06], r * np.array([.75, 1.15, .9]), 7, l[2], C=C, wide=1.3)
    for i in range(4): x = (i - 1.5); b = P[2] + d * .055 + v * x * r * .55; w = unit(d + v * x * .17); H.loft(bend([b, b + w * .05 * long + u * .008, b + w * .095 * long - u * .02], 2), r * np.array([.36, .33, .36, .27, .2]), 5, l[2], C=C); B.heap('Horn').spike([b + w * .088 * long - u * .015, b + w * .115 * long - u * .035], r * .2, 4, l[2], C=[.6, .25], steps=1)
    b = P[2] + d * .02 - v * s * r * .9; H.loft([b, b - v * s * .035 + d * .025 - u * .01, b - v * s * .045 + d * .055 - u * .025], r * np.array([.36, .34, .18]), 5, l[2], C=C)

def umbrella(n):
    B = Body('k_umbrella', .007, 260 + n); J = B.J; q = np.random.RandomState(n); P = B.heap('Creatures_Paper@coat'); W = B.heap('WoodDark'); m = 16 if n != 2 else 12; closed = n == 1; E = B.heap('Glaze@eyes')
    pr = {1: [(.012, 1.62), (.05, 1.57), (.115, 1.42), (.165, 1.22), (.19, 1.02), (.185, .84), (.2, .74)], 2: [(.012, 1.6), (.12, 1.55), (.27, 1.46), (.4, 1.33), (.5, 1.17), (.54, 1.08)], 3: [(.012, 1.62), (.075, 1.56), (.17, 1.42), (.25, 1.24), (.3, 1.06), (.33, .92)]}[n]; V = []; U = []; F = []; C = []; tear = set(q.choice(m, 3, False).tolist())
    for i, (r, z) in enumerate(pr):
        for j in range(m * 2): a = j / (m * 2) * math.tau; k = 1 if j % 2 == 0 else (.9 if not closed else .78); V.append(A(math.sin(a) * r * k, math.cos(a) * r * k, z - (.0 if j % 2 == 0 else .012 * (i > 2)))); U.append((j * .5 / 2 * .5, i / (len(pr) - 1) * .98 if n != 3 else i * .15)); C.append((1 if j % 2 == 0 else .72) * (1 - .1 * (i % 2)))
    for i in range(len(pr) - 1):
        for j in range(m * 2):
            if n != 1 and (j // 2) in tear and i >= len(pr) - 2 - (j // 2) % 2: continue
            F.append((i * m * 2 + j, i * m * 2 + (j + 1) % (m * 2), (i + 1) * m * 2 + (j + 1) % (m * 2), (i + 1) * m * 2 + j))
    P.put(V, F, U, C, 0)
    for j in range(m): a = j / m * math.tau; L = [A(math.sin(a) * (r + .004), math.cos(a) * (r + .004), z) for r, z in pr]; L[-1] = L[-1] + (L[-1] - L[-2]) * .18; W.loft(L, .007 if n != 2 else .009, 4, 0, C=.9)
    f = np.linspace(.02, 1, 5); W.loft([(0, 0, 1.56), (0, 0, 1.63), (0, 0, 1.67), (0, 0, 1.72)], [.035, .03, .02, .008], 8, 0); W.loft([(0, 0, 1.6), (0, 0, .62)], .02, 7, 0); r0 = {1: .165, 2: .38, 3: .24}[n]; fy = {1: .168, 2: .35, 3: .235}[n]; ez = {1: 1.24, 2: 1.36, 3: 1.25}[n]; tilt = A(0, 1, {1: .05, 2: .75, 3: .35}[n])
    if n == 2:  # below the open roof a body with a face
        B.tube([(0, 0, 1.38), (0, .0, 1.15), (0, .0, .92), (0, 0, .72)], [.05, .125, .14, .07], k=.05, steps=4); fy, ez, tilt = .13, 1.13, A(0, 1, .02)
        B.egg((0, .13, .945), (.085, .06, .03), k=.012, op='cut'); B.carve(1800, 'SkinRough@coat', lambda c, m_: c + m_ * .003 * fbm(c * 20, 3, 2)[:, None], lambda c, m_: .85, split=[('Creatures_Flesh', lambda c, m_: .06 - np.abs(c[:, 0]) - 20 * np.maximum(0, np.abs(c[:, 2] - .945) - .02) - 9 * (c[:, 1] < .06))])
    e = A(0, fy - .012, ez); R = .068 if n != 2 else .062; E.eye(e, R, tilt, 0, pupil=.42, sides=16); lid = B.heap('Creatures_Paper@light' if n != 2 else 'SkinRough@coat'); u = unit(np.cross(tilt, (1, 0, 0))) * -1; u = u if u[2] > 0 else -u; t_ = unit(tilt)
    for up in (1, -1): lid.loft([e + t_ * R * .62 + A(math.cos(x) * R * 1.12, 0, 0) + u * up * math.sin(x) * R * (.8 if up > 0 else .85) for x in np.linspace(0, math.pi, 9)], np.array([.4, .8, 1.1, 1.25, 1.3, 1.25, 1.1, .8, .4]) * .016, 6, 0, C=.8)
    mz = {1: .98, 2: .945, 3: .98}[n]; my = {1: .188, 2: .12, 3: .315}[n]
    if n != 2: B.heap('Creatures_Flesh').loft([A(math.sin(x) * .1, my - .035 * (1 - math.cos(x)) - .012, mz + .02 * math.cos(x * 2)) for x in np.linspace(-1.35, 1.35, 9)], np.array([.3, .7, .95, 1, 1, 1, .95, .7, .3]) * .036, 7, 0, C=.55, wide=.45); T = B.heap('Bone'); [T.spike([A(x, my + .008 - x * x * 2.5, mz + .025), A(x, my + .012 - x * x * 2.5, mz - .015)], .011, 4, 0, steps=1) for x in np.linspace(-.075, .075, 6)]
    tongue(B, [(0, my - .03, mz - .01), (0, my + .06, mz + .005), (.02, my + .11, mz - .1), (.05, my + .09, mz - .25), (.02, my + .14, mz - .35)], .034, {'chain': [0] + TAILS[0], 'soft': 1.})
    l = TAILS[0]; k = {'chain': [0] + l, 'soft': .6}; H = B.heap('Skin@light'); H.loft(bend([(0, .02, .78), (0, .06, .6), (0, .08, .4), (0, .03, .17), (0, .02, .09)], 4), .055 * np.interp(np.linspace(0, 1, 17), [0, .2, .42, .5, .7, .95, 1], [1.05, 1., .72, .82, .8, .5, .6]), 9, k, C=.95); H.loft([(0, -.04, .06), (0, .02, .075), (0, .1, .06), (0, .15, .045)], [.03, .042, .04, .02], 8, l[3], C=.95, wide=1.2, up=(0, 0, 1)); [H.loft([(x, .13, .05), (x * 1.1, .175, .04)], [.016, .012], 5, l[3], C=.95) for x in (-.03, -.01, .012, .034)]
    B.part(board((.11, .26, .025), (0, .05, .03), (0, 0, 0), 'WoodPale', 'y'), l[3]); [B.part(board((.1, .025, .055), (0, y, -.008), (0, 0, 0), 'WoodPale'), l[3]) for y in (-.02, .1)]
    for s, a in zip((-1, 1), ARMS): hand(B, a, s, .026, 'Skin@light', .95)
    if n == 3: [B.heap('Creatures_Paper@light').card(A(math.sin(a) * .3, math.cos(a) * .3, .95), unit(A(math.sin(a) * .2, math.cos(a) * .2, -1)), o(a), .3, .13, 3, {'chain': [0] + TAILS[i % 7], 'soft': 1.}, C=.8, curl=.4) for i, a in enumerate(np.arange(9) * .7)]
    B.finish('Creatures/Umbrella_%d' % n, reach=.2, floor=.45)

def lantern(n):
    B = Body('k_lantern', .007, 270 + n); J = B.J; q = np.random.RandomState(n); c = A(0, 0, 1.2); P = B.heap('Creatures_Paper@coat'); W = B.heap('WoodDark'); G = B.heap('Glow@glow'); hz = {1: .3, 2: .36, 3: .24}[n]; rr = {1: .24, 2: .19, 3: .27}[n]; m = 28; R1 = 15; sl = -.22 if n != 3 else -.1; V = []; F = []; U = []; C = []; prof = lambda t: rr * (.62 + .38 * math.sin(math.pi * t) ** (.6 if n != 3 else .8)); op = .11 if n != 3 else .085
    for i in range(R1):  # the paper is torn across into a mouth
        t = i / (R1 - 1)
        for j in range(m): a = j / m * math.tau; r = prof(t) * (1 + (.03 if i % 2 else -.012)); z = -hz + 2 * hz * t; front = max(0, math.cos(a)) ** .7; z += (op * front if t > .36 else -op * .75 * front if t < .32 else 0) * (1 - abs(t - .34) * .8); y = (.05 * front * (t < .34)); V.append(c + A(math.sin(a) * r, math.cos(a) * r + y, z)); U.append((a * rr / .5, t * 1.)); C.append(.72 + .34 * (i % 2) - .15 * abs(t - .5))
    for i in range(R1 - 1):
        for j in range(m):
            if i == int(.34 * (R1 - 1)) and math.cos((j + .5) / m * math.tau) > .0: continue
            F.append((i * m + j, (i + 1) * m + j, (i + 1) * m + (j + 1) % m, i * m + (j + 1) % m))
    P.put(V, [f[::-1] for f in F], U, C, 35)
    ig = int(.34 * (R1 - 1)); T = B.heap('Creatures_Paper@coat')
    for k, (row, s) in enumerate(((ig, 1), (ig + 1, -1))):  # ragged teeth of torn paper, a dark lip
        for j in range(-6, 7): a = j / m * math.tau; p = V[row * m + j % m]; d = A(math.cos(a), -math.sin(a), 0) * .022; T.put([p - d, p + d, p + A(0, -.01, s * .045 * (1.2 if j % 2 else .7))], [(0, 1, 2) if s < 0 else (1, 0, 2)], [(.1, .2), (.2, .2), (.15, .3)], [.8, .8, 1.1], 35)
    for z, r in ((hz + .012, prof(1) * 1.04), (-hz - .012, prof(0) * 1.04)): W.loft([c + (0, 0, z - .022), c + (0, 0, z - .02), c + (0, 0, z + .02), c + (0, 0, z + .022)], [r * .8, r, r, r * .8], 18, 35, C=.8)
    f = np.linspace(0, math.pi, 7); G.loft([c + (0, -.03, -.04 - (hz - .06) * math.cos(x) * -1) for x in f], (rr * .62) * np.sin(f) + .002, 12, 35, C=.8); I = B.heap('Iron'); I.loft([c + A(math.cos(x) * prof(1), 0, hz + .02 + math.sin(x) * .16) for x in np.linspace(0, math.pi, 9)], .008, 5, 35); I.loft([c + A(math.sin(x) * .025, 0, hz + .2 + .025 * math.cos(x)) for x in np.linspace(0, math.tau, 9)], .006, 4, 35)
    E = B.heap('Glaze@eyes'); K = B.heap('WoodDark'); es = [(0, .15 if n == 1 else .1)] if n == 1 else [(s * (.085 if n == 2 else .11), .15 if n == 2 else .11) for s in (-1, 1)]
    for x, z in es: t = (z + hz) / (2 * hz); r = prof(min(1, t)); a = math.asin(min(1, x / r)); d = unit(o(a)); R = .062 if n == 1 else .046; p = c + o(a) * (r - .012) + A(0, .02 * (n == 1), z + op * .5); E.eye(p, R, d + A(0, 0, -.05), 35, pupil=.4, sides=14); s = 1 if x >= 0 else -1; v = A(math.cos(a), -math.sin(a), 0); K.loft(bend([p + d * R * .75 - v * R * 1.25 + (0, 0, R * (1.0 if n == 1 or s > 0 else 1.55)) , p + d * R * .9 + (0, 0, R * 1.35), p + d * R * .75 + v * R * 1.25 + (0, 0, R * (1.55 if s > 0 and n != 1 else 1.0))], 3), np.array([.3, .8, 1.1, 1.2, 1.1, .8, .3]) * .014, 5, 35, C=.5)
    z = c[2] - hz * .36; tongue(B, [(0, rr * .5, z), (0, rr + .07, z - .02), (.02, rr + .14, z - .14), (.05, rr + .1, z - .3), (.0, rr + .16, z - .4)], .045 if n != 3 else .06, {'chain': [35], 'soft': 1.}); Rg = B.heap('Creatures_Rag@light'); Fl = B.heap('Creatures_Flame@glow')
    for j, l in enumerate(TAILS):
        a = j * math.tau / 7; sk = {'chain': [0] + l, 'soft': 1.}
        for k in range(3): b = o(a + k * .3) * prof(0) * .9 + c + A(0, 0, -hz - .02); Rg.card(b, unit(o(a + k * .3) * .12 - A(0, 0, 1)), o(a), q.uniform(.4, .72), .14, 5, sk, C=np.repeat(np.linspace(.55, .95, 6), 2), curl=q.uniform(-.4, .4)) if n != 3 or k == 0 else None
    for i in range(5): tongues(Fl, B, [(c + (0, 0, hz - .02) + o(i * 1.26) * .05, o(i * 1.26))], .2, .1, 35, 1., q=q, n=3)
    if n == 3: [hand(B, a, s, .027, 'Creatures_Rag@light' if False else 'Skin@light', .8, 1.3) for s, a in zip((-1, 1), ARMS)]; [W.loft(bend([c + A(s * .1, 0, hz + .03), c + A(s * .2, .03, hz + .1), c + A(s * .22, .1, hz + .2)], 3), np.linspace(.024, .004, 7), 6, 35) for s in (-1, 1)]
    if n == 2: [B.heap('Creatures_Paper@light').card(c + A(s * (rr + .012), .02, .12), (0, .1 * s, -1), (s, .2, 0), .42, .09, 2, 35, C=.95) for s in (-1, 1)]
    B.finish('Creatures/Lantern_%d' % n, ground=False, reach=.18, floor=.5)

def human_head(B, H, z, skin, mouth=.03, old=1., brow=1., ears=True, cheeks=.0, nose=1.):
    """A head with a face, sculpted, that looks to +y. z: its size (1: 24 cm high)."""
    g = lambda x, y, z_: H + A(x, y, z_) * z; e = lambda *r: tuple(q * z for q in r)
    B.egg(g(0, -.015, .035), e(.083, .1, .092), k=.02, skin=skin).egg(g(0, .02, -.035), e(.066, .078, .085), k=.04, skin=skin).tube([g(0, .055, -.095), g(0, .072, -.105)], e(.03, .02), k=.03, skin=skin)
    B.tube([g(-.055, .062, .03), g(0, .086, .024), g(.055, .062, .03)], e(.012, .014, .012), k=.02, skin=skin, steps=3)
    for s in (-1, 1): B.egg(g(s * .032, .092, .004), e(.021, .024, .013), k=.012, skin=skin, op='cut').tube([g(s * .012, .094, .02), g(s * .034, .092, .03 + .006 * brow), g(s * .06, .07, .028 + .012 * brow)], e(.009, .012, .007), k=.012, skin=skin, steps=3).egg(g(s * .048, .062, -.026 - .012 * cheeks), e(.02, .02, .014 + .008 * cheeks), k=.022, skin=skin).tube([g(s * .02, .095, -.03), g(s * .036, .083, -.055), g(s * .034, .075, -.078)], e(.003, .004, .003), k=.01, skin=skin, op='cut', steps=2).tube([g(s * .017, .094, -.009), g(s * .032, .092, -.017), g(s * .048, .08, -.01)], e(.004, .006, .004), k=.008, skin=skin, steps=2); ears and B.egg(g(s * .084, -.01, .0), e(.011, .022, .034), (0, 0, -s * 20), k=.01, skin=skin).egg(g(s * .094, .0, .0), e(.006, .011, .02), k=.006, skin=skin, op='cut')
    B.tube([g(0, .092, .022), g(0, .108 * (.5 + .5 * nose), -.004), g(0, .096 + .026 * nose, -.028)], e(.009, .011, .015), k=.012, skin=skin, steps=2); [B.egg(g(s * .012, .1 + .008 * nose, -.032), e(.009, .012, .008), k=.008, skin=skin) for s in (-1, 1)]
    B.tube([g(-.034, .078, -.06), g(0, .098, -.057), g(.034, .078, -.06)], e(.006, .009, .006), k=.01, skin=skin, steps=3).tube([g(-.03, .078, -.063 - mouth * 1.5), g(0, .094, -.066 - mouth * 1.6), g(.03, .078, -.063 - mouth * 1.5)], e(.006, .01, .006), k=.01, skin=skin, steps=3).tube([g(-.03, .083, -.064 - mouth * .7), g(0, .1, -.064 - mouth * .7), g(.03, .083, -.064 - mouth * .7)], e(.2 * mouth + .003, .62 * mouth + .002, .2 * mouth + .003), k=.004, skin=skin, op='cut', steps=3); return g, B.prims[-1]['d']
def hair(B, H, g, z, material, count, length, skin, wild=.2, seed=1, wide=.03, drop=1., back=False):
    """Long locks as flat, bent strands from the top of the head."""
    q = np.random.RandomState(seed); K = B.heap(material)
    for i in range(count):
        a = q.uniform(-2.5, 2.5) + math.pi; v = q.uniform(.12, 1.25); d = A(math.sin(a) * math.sin(v), math.cos(a) * math.sin(v), math.cos(v)); p = g(d[0] * .087, -.015 + d[1] * .104, .037 + d[2] * .096); L = length * q.uniform(.6, 1.2); o_ = unit(A(d[0] * 1.1, d[1] * .9 - .25, .05)); k = .06 * z; pts = [p, p + unit(o_ + A(0, 0, .5)) * k, p + o_ * k * 1.6 - A(0, 0, .4) * k]; vel = unit(A(q.normal(0, wild) + d[0] * .4, -abs(q.normal(0, wild)) - .25, -drop)); [pts.append(pts[-1] + (vel + A(math.sin(j * 1.7 + i) * wild, math.cos(j * 1.3 + i) * wild, 0)) * L / 4) for j in range(4)]; P = bend(pts, 2); n = len(P); K.loft(P, wide * z * np.interp(np.linspace(0, 1, n), [0, .2, .6, 1], [.5, .8, .7, .06]) * q.uniform(.7, 1.2) * .5, 4, skin, C=np.linspace(.55, 1.05, n) * q.uniform(.75, 1.1), wide=.35 if abs(d[0]) > .4 else 2.2)

def flying_head(n):
    B = Body('k_head', .0055, 280 + n); J = B.J; q = np.random.RandomState(n); z = 2.05; H = J[36] + A(0, .0, -.12); g, mouth = human_head(B, H, z, 36, mouth=.04 if n != 3 else .026, brow=1. if n != 3 else -.6, ears=n != 2, cheeks=.7, nose=1. if n != 2 else 1.7); M = 'Skin@coat'
    B.tube([g(0, -.01, -.07), g(0, -.02, -.13), g(0, -.02, -.165)], np.array([.045, .04, .042]) * z, k=.03, skin=36, steps=3)
    if n == 2:  # ears so large that it flies with them
        for s in (-1, 1): B.tube([g(s * .075, -.01, .0), g(s * .13, -.03, .04), g(s * .22, -.06, .1), g(s * .3, -.09, .13)], np.array([.04, .06, .055, .012]) * z, k=.02, skin=36, steps=5, flat=((s * .25, 1, 0), .3)).tube([g(s * .1, .012, .005), g(s * .17, .0, .055), g(s * .25, -.03, .1)], np.array([.018, .034, .015]) * z, k=.01, skin=36, op='cut', steps=4)
    tone = lambda c, m: (.8 + .12 * fbm(c * 9, 3, 4)) * (1 - .4 * np.exp(-(((c - g(0, .09, .005)) * [.55, 1, 1] / (z * .022)) ** 2).sum(1) * .5)) * (1 - .6 * smooth(H[2] - .125 * z - c[:, 2], 0, .05 * z))
    B.carve(5200, M, lambda c, m: c + m * (.0022 * fbm(c * 26, 3, 3) - .0028 * np.exp(-(np.sin(c[:, 2] * 260 / z + 2 * noise(c * 9, 3)) / .35) ** 2) * smooth(c[:, 2], H[2] + .035 * z, H[2] + .05 * z) * (c[:, 1] > H[1]) - .002 * np.exp(-(noise(c * 14, 9) / .06) ** 2) * (n == 2))[:, None], tone, split=[('Creatures_Flesh', lambda c, m: np.maximum(.004 - mouth(c), H[2] - .158 * z - c[:, 2]))], cavity=.55, crease=60); E = B.heap('Glow@eyes' if n != 3 else 'Glaze@eyes'); [E.eye(g(s * .032, .074, .003), .0195 * z, (s * .12, 1, -.02), 36, pupil=.28) for s in (-1, 1)]; T = B.heap('Bone'); mz = -.064 - (.04 if n != 3 else .026) * .7
    for i in range(10): x = -.027 + .006 * i; h = .02 if i in (2, 7) else .009; T.spike([g(x, .091 - x * x * 7, -.058), g(x, .094 - x * x * 7, -.06 - h)], .0036 * z, 4, 36, steps=1, power=.5, C=.95); T.spike([g(x, .087 - x * x * 7, mz - .024), g(x, .09 - x * x * 7, mz - .024 + h * .8)], .0034 * z, 4, 36, steps=1, power=.5, C=.9)
    if n == 1: hair(B, H, g, z, 'Hair@accent', 210, .62, 36, .22, 3, .034, drop=.9)
    if n == 2: hair(B, H, g, z, 'Hair@accent', 60, .2, 36, .3, 4, .03, drop=.6); tongue(B, [g(0, .06, mz), g(0, .115, mz - .005), g(.01, .13, mz - .05), g(.02, .115, mz - .1)], .03, 36)
    if n == 3:
        hair(B, H, g, z, 'Hair@accent', 130, .28, 36, .12, 5, .034, drop=1.); K = B.heap('Hair@accent'); K.loft([g(0, -.05, .11), g(0, -.055, .135), g(0, -.06, .165), g(0, -.06, .185)], np.array([.035, .03, .042, .015]) * z, 9, 36, C=.8); B.heap('WoodRed').loft([g(-.09, -.06, .15), g(.09, -.055, .165)], .0045 * z, 5, 36)
    Fl = B.heap('Creatures_Flesh')
    for i in range(9 if n != 3 else 14): a = i * 2.4; p = g(math.sin(a) * .025, -.02 + math.cos(a) * .025, -.15); L = q.uniform(.12, .3) * (1.5 if n == 3 else 1); Fl.loft(bend([p, p + A(math.sin(a) * .03, math.cos(a) * .03 - .02, -L * .5), p + A(math.sin(a + 1) * .05, math.cos(a + 1) * .05 - .05, -L)], 3), np.linspace(.014, .003, 7), 5, TAILS[i % 7][0] if False else 36, C=.8)
    for i in range(16): a = i * .3927; G = B.heap('Creatures_Flame@light'); p = g(math.sin(a) * .035, -.02 + math.cos(a) * .035, -.13); G.card(p, unit(o(a) * .25 - A(0, .12, 1)), o(a), q.uniform(.18, .34), .1, 3, 36, C=.7, curl=.5) if n == 1 and i % 2 else None
    B.finish('Creatures/FlyingHead_%d' % n, ground=False, reach=.15, floor=.45)

def monk(n):
    B = Body('k_monk', .0085, 290 + n); J = B.J; q = np.random.RandomState(n); H = J[36] + A(0, .04, .0); E = B.heap('Glow@eyes'); M = 'SkinRough@coat'
    B.egg(H + (0, -.02, .02), (.19, .21, .2), k=.04, skin=36).egg(H + (0, .03, -.09), (.145, .15, .12), k=.06, skin=36).tube([(0, -.02, 1.25), (0, -.04, 1.05), (0, -.03, .75), (0, 0, .4), (0, 0, .05)], [.17, .23, .25, .3, .42], k=.08, skin=0, steps=4, flat=((1, 0, 0), 1.2))
    for s, a in zip((-1, 1), ARMS): P = J[a]; B.egg((s * .2, -.02, 1.13), (.12, .12, .11), k=.08, skin=0).tube([(s * .2, -.0, 1.12), P[0], P[1], P[2]], [.105, .09, .07, .06], k=.04, skin={'chain': [0] + a, 'soft': .7}, steps=3); d = unit(P[2] - P[1]); v = np.cross(d, (0, 0, 1)); [B.tube([P[2] + v * (i - 1.5) * .025, P[2] + d * .08 + v * (i - 1.5) * .042, P[2] + d * .16 + v * (i - 1.5) * .045 - (0, 0, .05)], [.036, .026, .009], k=.015, skin=a[2], steps=3) for i in range(4)]
    big = .05; [B.egg(H + A(s * .075, .175, .01), (.062, .06, .046), k=.03, skin=36, op='cut').tube([H + A(s * .15, .11, .075), H + A(s * .075, .175, .07), H + A(s * .015, .18, .04)], [.022, .034, .022], k=.03, skin=36, steps=3) for s in (-1, 1)]
    if n == 2: B.egg(H + (0, .165, -.12), (.07, .06, .045), k=.02, skin=36, op='cut'); mouth = B.prims[-1]['d']
    elif n == 3: B.tube([H + A(-.13, .09, -.08), H + A(0, .17, -.12), H + A(.13, .09, -.08)], [.012, .02, .012], k=.012, skin=36, op='cut', steps=3); mouth = B.prims[-1]['d']
    else: mouth = lambda c: np.full(len(c), 1.)
    for i in range(16): a = i * .3927 + .1; r = q.uniform(.4, .55); B.tube([o(a) * (r - .16) + A(0, 0, .16), o(a) * r + A(0, 0, .16), o(a) * (r + .08) + A(0, 0, .04)], [.09, .06, .02], k=.06, skin={'chain': [0] + TAILS[i % 7], 'soft': 1.} if False else 0, steps=2)
    wet = lambda c: noise(np.stack([np.arctan2(c[:, 0], c[:, 1]) * 7, c[:, 2] * 1.4, c[:, 1] * 2], 1), 5); hd = lambda c: smooth(c[:, 2], H[2] - .2, H[2] - .1)
    hold = lambda c, W: W
    B.carve(8200, M, lambda c, m: c + m * ((.016 * np.abs(wet(c)) + .006 * noise(c * 17, 3)) * (1 - .85 * hd(c)) + .003 * fbm(c * 20, 3, 3))[:, None], lambda c, m: (.62 + .3 * smooth(c[:, 2], .3, 1.4) + .12 * m[:, 2]), split=[('Slime@accent', lambda c, m: .34 - c[:, 2] + .2 * noise(c * [6, 6, 2], 3))] + ([('Creatures_Flesh', lambda c, m: .008 - mouth(c))] if n != 1 else []), cavity=.5)
    for s in (-1, 1): E.eye(H + A(s * .076, .138, .008), big, (s * .15, 1, -.05), 36, pupil=.2)
    F = B.heap('Creatures_Rag@light'); Sp = B.heap('Slime@accent')
    for i in range(26): a = i * .2417; F.card(o(a) * .46 + A(0, 0, .03), unit(o(a) + (0, 0, .4)), (0, 0, 1), .2, .2, 2, 0, C=1.1, curl=.9)
    for i in range(16): a = q.uniform(0, 6.3); p = o(a) * q.uniform(.45, .62) + A(0, 0, q.uniform(.08, .4)); r = q.uniform(.008, .018); Sp.loft([p - (0, 0, r), p, p + (0, 0, r * 1.4)], [r * .5, r, r * .2], 5, 0, C=1.2)
    W = B.heap('Creatures_Rag@accent')  # weed and torn nets on the shoulders
    for j, l in enumerate(TAILS):
        a = j * math.tau / 7
        for k in range(3 if n != 2 else 2): b = o(a + k * .3) * A(.27, .2, 0) + A(0, -.03, q.uniform(.95, 1.17)); W.card(b, unit(o(a) * .25 - A(0, 0, 1)), o(a + k * .3), q.uniform(.4, .75), .13, 5, {'chain': [0] + l, 'soft': 1.}, C=np.repeat(np.linspace(.8, .5, 6), 2), curl=.4)
    if n == 2: hair(B, H, lambda x, y, z_: H + A(x, y, z_) * 2.05, 2.05, 'Hair@accent', 90, .5, 36, .1, 3, .035)
    if n == 3:  # a string of great wooden beads
        for i in range(17): t = i / 16 * math.tau; p = A(math.sin(t) * .235, .02 + math.cos(t) * .2, 1.13 - .1 * max(0, math.cos(t)) ** 1.5); f = np.linspace(0, math.pi, 5); B.heap('WoodDark').loft([p + A(0, 0, -.036 * math.cos(x)) for x in f], .036 * np.sin(f) + .002, 7, 0)
        [B.tube([(0, 0, 0), (0, 0, .01)], .001) for _ in ()]; R = B.heap('Bone'); [R.spike([H + A(x, .165 - x * x * 3, -.1), H + A(x, .17 - x * x * 3, -.135)], .01, 4, 36, steps=1) for x in np.linspace(-.08, .08, 9)]
    B.finish('Creatures/SeaMonk_%d' % n, reach=.35, floor=.4)

def cloth(n):
    B = Body('k_cloth', .007, 300 + n); J = B.J; q = np.random.RandomState(n); C1 = B.heap('Creatures_Rag@coat'); H = J[36]; E = B.heap('Glaze@eyes' if n != 3 else 'Glow@eyes'); L = B.heap('Linen')
    def strip(P, W, up, skin, C=1., m=6, fold=.0, v1=.95, ends=True):  # a band of cloth with folds
        P = bend(P, 7 if n == 2 and len(P) > 5 else 4); N_ = len(P); V = []; U = []; F = []; cc = []; T = np.gradient(P, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); u = np.asarray(up, float)
        for i in range(N_):
            u = unit(u - T[i] * (u @ T[i])); w = np.cross(T[i], u); t = i / (N_ - 1)
            for j in range(m + 1): x = -1 + 2 * j / m; V.append(P[i] + w * x * W / 2 * (1 - .25 * t) + u * (fold * math.sin(x * 5 + i * .35) + .5 * fold * math.sin(x * 9 - i * .2))); U.append((j / m, .02 + (v1 - .02) * t)); cc.append(.82 + .2 * math.sin(x * 5 + i * .35))
        [F.append((i * (m + 1) + j, i * (m + 1) + j + 1, (i + 1) * (m + 1) + j + 1, (i + 1) * (m + 1) + j)) for i in range(N_ - 1) for j in range(m)]; C1.put(V, F, U, np.array(cc) * C, skin); return P
    if n in (1, 2):  # a long strip that flies, with a small face and arms
        l = TAILS[3]; k = lambda p: np.where((p[:, 2] > .92)[:, None], B.weights(p, {'chain': [0, 35, 36], 'soft': 1.}), B.weights(p, {'chain': [0] + l, 'soft': 1.})); w = .3 if n == 1 else .36
        P = strip([(0, .16, 1.62), (0, .1, 1.5), (0, .1, 1.35), (.13, .04, 1.15), (-.13, -.1, .95), (.16, -.18, .72), (-.15, -.3, .5), (.14, -.52, .4), (-.05, -.78, .3)] if n == 2 else [(0, .16, 1.62), (0, .1, 1.52), (0, .1, 1.35), (0, .02, 1.12), (0, -.07, .9), (0, -.1, .66), (0, -.22, .44), (0, -.42, .3), (0, -.62, .34), (0, -.8, .22)], w, (0, 1, .3), k, fold=.022)
        B.egg((0, .075, 1.38), (.12, .05, .15), k=.03, skin=36); [B.egg((s * .05, .125, 1.415), (.034, .03, .022), (0, s * 18, 0), k=.015, skin=36, op='cut') for s in (-1, 1)]; B.egg((0, .13, 1.31), (.05, .03, .02 if n == 1 else .035), k=.012, skin=36, op='cut'); mouth = B.prims[-1]['d']; B.carve(1400, 'Linen@coat', lambda c, m: c + m * (.006 * np.sin(c[:, 2] * 60 + 3 * noise(c * 8, 3)) + .002 * noise(c * 30, 2))[:, None], lambda c, m: .92, split=[('Creatures_Flesh', lambda c, m: .004 - mouth(c))], cavity=.6)
        [E.eye((s * .05, .098, 1.415), .026, (s * .15, 1, 0), 36, pupil=.45, slit=1 if n == 1 else .4) for s in (-1, 1)]
        for s, a in zip((-1, 1), ARMS): p = J[a]; strip([p[0] * [.6, 1, 1] + (0, .04, 0), p[1] + (0, 0, .02), p[2], p[2] + unit(p[2] - p[1]) * .12 - (0, 0, .06)], .085, (0, 0, 1), {'chain': [0] + a, 'soft': 1.}, m=3, fold=.008, v1=.95); hand(B, a, s, .019, 'Linen@coat', .95)
        for j in (0, 1, 2, 4, 5, 6): a = j * math.tau / 7; C1.card(o(a) * A(.1, .06, 0) + A(0, -.02, 1.0 - .02 * j), unit(o(a) * .3 - A(0, .15, 1)), o(a), q.uniform(.35, .6), .09, 5, {'chain': [0] + TAILS[j], 'soft': 1.}, C=np.repeat(np.linspace(.6, 1, 6), 2), curl=.4)
        if n == 2: [C1.card(H + A(math.sin(a) * .1, .04 * math.cos(a) - .02, .1), (math.sin(a) * .5, -.35 + .5 * math.cos(a), -.9), o(a), q.uniform(.35, .7), .1, 5, {'chain': [0, 35, 36], 'soft': 1.}, C=np.repeat(np.linspace(.35, .8, 6), 2), curl=.3) for a in np.linspace(1.3, 5., 13)]; [B.heap('Bone').spike([(x, .118, 1.335), (x, .125, 1.3)], .007, 4, 36, steps=1) for x in np.linspace(-.035, .035, 7)]
    if n == 3:  # a shroud with nobody in it
        for lay, (r0, cnt) in enumerate(((1., 10), (.8, 8))):
            for j in range(cnt): a = j / cnt * math.tau + lay * .3; l = TAILS[int(round(a / math.tau * 7)) % 7]; P = [H + o(a) * .03 + (0, 0, .17), H + o(a) * .12 + (0, -.0, .08), H + o(a) * A(.13, .13, 0) - (0, 0, .1), o(a) * A(.2, .14, 0) * r0 + (0, 0, 1.14), o(a) * A(.21, .15, 0) * r0 + (0, 0, .85), o(a) * .24 * r0 + (0, 0, .5), o(a) * .3 * r0 + (0, 0, .12)]; k = (lambda l: (lambda p: np.where((p[:, 2] > 1.05)[:, None], B.weights(p, {'chain': [0, 35, 36], 'soft': 1.}), B.weights(p, {'chain': [0] + l, 'soft': 1.}))))(l)
            for j in range(cnt):
                a = j / cnt * math.tau + lay * .3; l = TAILS[int(round(a / math.tau * 7)) % 7]; k = (lambda l: (lambda p: np.where((p[:, 2] > 1.05)[:, None], B.weights(p, {'chain': [0, 35, 36], 'soft': 1.}), B.weights(p, {'chain': [0] + l, 'soft': 1.}))))(l); front = math.cos(a) > .75; top = [H + o(a) * .02 + (0, -.01, .18), H + o(a) * .11 + (0, -.01, .1), H + o(a) * .145 - (0, .0, .06)]; low = [o(a) * A(.2, .15, 0) * r0 + (0, 0, 1.13), o(a) * A(.2, .15, 0) * r0 + (0, 0, .85), o(a) * .25 * r0 + (0, 0, .5), o(a) * .32 * r0 + (0, 0, .1 + .1 * lay)]
                strip((top if not front else []) + low, .19 if lay == 0 else .2, o(a), k, C=1. if lay == 0 else .6, m=4, fold=.014)
        f = np.linspace(0, math.pi, 7); B.heap('Coal').loft([H + (0, -.0, .02 - .13 * math.cos(x)) for x in f], .098 * np.sin(f) + .002, 10, 36, C=.15); B.heap('Coal').loft([(0, 0, 1.15), (0, 0, .8), (0, 0, .4)], [.15, .15, .1], 8, 0, C=.12); [E.eye(H + A(s * .04, .085, .03), .02, (s * .15, 1, 0), 36, pupil=.15) for s in (-1, 1)]; hood = [H + A(math.sin(x) * .115, .075 + .03 * math.cos(x), .035 + .14 * math.cos(x)) for x in np.linspace(-2.3, 2.3, 11)]; L2 = B.heap('Linen@coat'); L2.loft(hood, .02, 6, 36, C=.9)
        for s, a in zip((-1, 1), ARMS): p = J[a]; [strip([p[0] * [.7, 1, 1] + (0, 0, .03), p[1] + o(b) * .035, p[2] + o(b) * .05 + (0, 0, -.02), p[2] + o(b) * .07 - (0, 0, .2)], .12, unit(o(b) + (0, 0, .2)), {'chain': [0] + a, 'soft': 1.}, m=3, fold=.008) for b in (0, 2.1, 4.2)]; hand(B, a, s, .021, 'Bone', .9, 1.25)
    B.finish('Creatures/%s_%d' % (('ClothSpirit', n)), ground=False, reach=.18, floor=.45)

MAKE = {'Wisp': (wisp, 3), 'BellSpirit': (bell, 3), 'Flame': (flame, 3), 'Wave': (wave, 3), 'Cloud': (cloud, 3), 'Umbrella': (umbrella, 3), 'Lantern': (lantern, 3), 'FlyingHead': (flying_head, 3), 'SeaMonk': (monk, 3), 'ClothSpirit': (cloth, 3)}
if __name__ == '__main__':
    for k, (f, c) in MAKE.items():
        for i in range(1, c + 1):
            if not ARGS or k in ARGS or '%s_%d' % (k, i) in ARGS: f(i)
