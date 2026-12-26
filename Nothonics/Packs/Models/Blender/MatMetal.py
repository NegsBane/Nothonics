"""Metals. Their color is how much they reflect; dirt, rust and patina are not metal."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from Paint import *

def hammered(U, V, f, s, deep=.0012, meters=1.):
    """Flat round dents, one over the other."""
    h = 0
    for k, (g, m) in enumerate(((f, 1.), (int(f * 1.37), .7))): K = Cells(*warp(U, V, .15 / g, g, s + k), g, g, s + k, 1.); h = h + m * np.clip(K.d, 0, .75) ** 2 * (.5 + pick(K.id, s + k))
    return blur(h, 1.5) * deep * 2 + deep * .8 * fbm(U, V, 5, 5, 3, s + 9)
def scratches(n, s, count, long=.03, wide=.0007):
    r = rs(s); x, y = spread(count, s); return np.clip(Strewn(n).lay(x, y, r.rand(count) * 6.3, r.uniform(.2, 1, count) * long, wide, 0, lambda a, b, i: np.clip(1 - a * a, 0, 1) * r.uniform(.2, 1), r.normal(0, .12, count)).H, 0, 1)
def metal(name, s, dark, base, light, dents_=16, deep=.0011, rough=(.3, .5), dirt=None, much=.12, scratch=500, n=1024, meters=1., dirtrough=.85, bump=1.5, fine=.4):
    U, V = grid(n); h = hammered(U, V, dents_, s, deep) if dents_ else .0004 * fbm(U, V, 6, 6, 3, s); big = fbm(*warp(U, V, .03, 5, s), 4, 4, 6, s + 20); f = fbm(U, V, 90, 90, 3, s + 21); d = dents(h, 14 * n / 1024); sc = scratches(n, s + 22, scratch)
    c = ramp(np.clip(.5 + .35 * big - .28 * d + .08 * f + .25 * sc, 0, 1), dark, base, light); r = mix(rough[0], rough[1], np.clip(.5 + .5 * big + .3 * d + fine * .3 * f, 0, 1)) + .08 * sc; m = np.ones_like(U)
    if dirt: on = cover(.5 * d + .7 * fbm(U, V, 7, 7, 6, s + 23), much, .3); g = ramp(np.clip(.5 + .5 * fbm(U, V, 30, 30, 4, s + 24), 0, 1), *dirt); c = mix(c, g, .9 * on); m = 1 - on; r = mix(r, dirtrough, on); h = h + on * (.0003 + .0003 * f)
    save(name, h - .0002 * sc + .00006 * f, c, r, m, meters=meters, bump=bump, sink=.25)
@material
def Iron(): metal('Iron', 3, '2E2D2F', '464548', '6A696C', 18, .0013, (.38, .62), ('35241B', '54392A'), .10, 700)
@material
def Steel(): metal('Steel', 13, '8C8E92', 'B0B2B5', 'CFD0D1', 13, .0006, (.22, .42), ('4A4038', '6B5A4A'), .05, 1100)
@material
def Gold(): metal('Gold', 23, 'B98534', 'E3B252', 'F2CF7C', 12, .0007, (.18, .36), ('5A3E1C', '7A5728'), .07, 500, 512)
@material
def Silver(): metal('Silver', 33, '9C9A98', 'D2D0CC', 'ECEBE8', 12, .0006, (.18, .36), ('3A3633', '5C5751'), .10, 600, 512)
@material
def Brass(): metal('Brass', 43, '8D6A33', 'C29C54', 'DDBE7B', 14, .0007, (.24, .44), ('43351F', '5F5030'), .10, 600, 512)
@material
def Copper(): metal('Copper', 53, '8C4A30', 'C67B58', 'E3A181', 15, .0010, (.24, .44), ('3F2820', '5C4034'), .11, 600, 512)
@material
def Bronze(): metal('Bronze', 63, '5E4527', '8D6B40', 'B18E5C', 14, .0008, (.3, .5), ('2E2618', '4A4530'), .13, 500, 512)
def eaten(U, V, s):
    a, b = warp(U, V, .03, 6, s, 5); return fbm(a, b, 5, 5, 6, s + 1), fbm(a, b, 40, 40, 4, s + 2)
@material
def BronzeGreen():
    U, V = grid(); s = 73; h = hammered(U, V, 14, s, .0009); q, f = eaten(U, V, s + 3); d = dents(h, 14); drip = fbm(U, V, 22, 3, 5, s + 9); on = cover(.8 * q + .35 * d + .5 * drip + .25 * f, .56, .4); c = ramp(np.clip(.5 + .5 * q - .3 * d, 0, 1), '4A3820', '70552F', '9A7A48'); g = ramp(np.clip(.5 + .35 * drip + .4 * f + .2 * q, 0, 1), '2F4F46', '4D7567', '6E9384', '94AFA0'); save('BronzeGreen', h + on * (.0005 + .0004 * f), mix(c, g, on), mix(.42, .88, on), 1 - on, bump=1.5)
@material
def IronRust():
    U, V = grid(); s = 83; h = hammered(U, V, 16, s, .0012); q, f = eaten(U, V, s + 3); d = dents(h, 14); on = cover(.8 * q + .3 * d + .35 * f, .72, .25); pit = cover(fbm(U, V, 60, 60, 4, s + 8), .16, .08) * on; K = Cells(*warp(U, V, .01, 20, s + 9), 34, 34, s + 9, .9); flake = smooth(K.edge, .02, .12) * (pick(K.id, s) - .3) * smooth(q, .0, .4)
    c = ramp(np.clip(.5 + .3 * q, 0, 1), '323033', '4E4C4F', '6A6769'); g = ramp(np.clip(.45 + .4 * f + .3 * fbm(U, V, 9, 9, 5, s + 10) + .2 * flake, 0, 1), '3A2017', '5F3823', '7C4D30', '966A45'); g = tone(g, 1 - .4 * pit); save('IronRust', h + on * (.0007 + .0008 * f) + .0008 * flake * on - .0012 * pit, mix(c, g, on), mix(.5, .93, on), (1 - on), bump=1.5)
if __name__ == '__main__': run()
